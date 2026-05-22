"""
tcn_train_py.py – 纯 Python/NumPy 实现的 TCN 训练脚本
stdout 格式与 C 版 tcn_train.exe 完全一致，供 GUI 解析。

架构：
  帧长 = 48，4 层 dilated causal conv
  K=3, dilation = 1,2,4,8, hidden=8, input/output=1
  激活函数: ReLU
  损失函数: MSE
  优化器:   Adam (USE_ADAM=True) 或 SGD+Momentum (USE_ADAM=False)
"""

import sys
import math
import numpy as np

# ======================================================================
# 超参数
# ======================================================================
FRAME_LEN   = 48
KERNEL_SIZE = 3
NUM_LAYERS  = 4
INPUT_CH    = 1
HIDDEN_CH   = 8
OUTPUT_CH   = 1
DILATIONS   = [1, 2, 4, 8]

NUM_SAMPLES = 200
EPOCHS      = 2000
LR          = 1e-3
MOMENTUM    = 0.9
BETA1       = 0.9
BETA2       = 0.999
EPS_ADAM    = 1e-8
PRINT_EVERY = 10
USE_ADAM    = True   # False → SGD + Momentum


# ======================================================================
# 工具函数
# ======================================================================
def relu(x: np.ndarray) -> np.ndarray:
    return np.maximum(0.0, x)

def relu_grad(x: np.ndarray) -> np.ndarray:
    return (x > 0).astype(np.float32)

def mse_loss(pred: np.ndarray, target: np.ndarray) -> float:
    diff = pred - target
    return float(np.mean(diff * diff))

def mse_grad(pred: np.ndarray, target: np.ndarray) -> np.ndarray:
    return 2.0 * (pred - target) / pred.size

def xavier(shape: tuple, fan_in: int) -> np.ndarray:
    scale = math.sqrt(2.0 / fan_in)
    return np.random.uniform(-scale, scale, size=shape).astype(np.float32)


# ======================================================================
# Adam / SGD 优化器
# ======================================================================
class AdamOpt:
    def __init__(self, shape):
        self.m = np.zeros(shape, np.float32)
        self.v = np.zeros(shape, np.float32)
        self.t = 0

    def step(self, param: np.ndarray, grad: np.ndarray):
        self.t += 1
        self.m = BETA1 * self.m + (1 - BETA1) * grad
        self.v = BETA2 * self.v + (1 - BETA2) * grad * grad
        m_hat  = self.m / (1 - BETA1 ** self.t)
        v_hat  = self.v / (1 - BETA2 ** self.t)
        param -= LR * m_hat / (np.sqrt(v_hat) + EPS_ADAM)


class SGDOpt:
    def __init__(self, shape):
        self.vel = np.zeros(shape, np.float32)

    def step(self, param: np.ndarray, grad: np.ndarray):
        self.vel = MOMENTUM * self.vel + grad
        param   -= LR * self.vel


def make_opt(shape):
    return AdamOpt(shape) if USE_ADAM else SGDOpt(shape)


# ======================================================================
# Dilated Causal Conv 前向、反向
# ======================================================================
def dilated_causal_conv_fwd(x: np.ndarray, W: np.ndarray, b: np.ndarray,
                             dilation: int) -> np.ndarray:
    """
    x : (in_ch, T)
    W : (out_ch, in_ch, K)
    b : (out_ch,)
    → (out_ch, T)
    """
    out_ch, in_ch, K = W.shape
    T = x.shape[1]
    out = np.zeros((out_ch, T), np.float32)
    for k in range(K):
        shift = (K - 1 - k) * dilation   # causal padding offset
        src = np.arange(T) - shift        # source indices (may be < 0)
        valid = src >= 0
        if valid.any():
            # x[:, src[valid]] shape: (in_ch, n_valid)
            # W[:, :, k]       shape: (out_ch, in_ch)
            out[:, valid] += W[:, :, k] @ x[:, src[valid]]
    out += b[:, None]
    return out


def dilated_causal_conv_bwd(x: np.ndarray, W: np.ndarray,
                              d_out: np.ndarray, dilation: int):
    """
    返回 (dW, db, dx)
    """
    out_ch, in_ch, K = W.shape
    T = x.shape[1]
    dW = np.zeros_like(W)
    db = d_out.sum(axis=1)         # (out_ch,)
    dx = np.zeros_like(x)
    for k in range(K):
        shift = (K - 1 - k) * dilation
        src   = np.arange(T) - shift
        valid = src >= 0
        t_idx = np.where(valid)[0]    # 目标 t
        s_idx = src[valid]            # 对应源 t
        # dW[:, :, k] += d_out[:, t_idx] @ x[:, s_idx].T
        dW[:, :, k] += d_out[:, t_idx] @ x[:, s_idx].T
        # dx[:, s_idx] += W[:, :, k].T @ d_out[:, t_idx]
        dx[:, s_idx] += W[:, :, k].T @ d_out[:, t_idx]
    return dW, db, dx


# ======================================================================
# TCNBlock
# ======================================================================
class TCNBlock:
    def __init__(self, in_ch: int, out_ch: int, dilation: int):
        self.in_ch    = in_ch
        self.out_ch   = out_ch
        self.dilation = dilation

        # 主卷积
        self.W = xavier((out_ch, in_ch, KERNEL_SIZE), in_ch * KERNEL_SIZE)
        self.b = np.zeros(out_ch, np.float32)
        self.dW = np.zeros_like(self.W)
        self.db = np.zeros_like(self.b)

        # 1x1 残差投影（仅 in_ch != out_ch 时启用）
        self.use_proj = (in_ch != out_ch)
        if self.use_proj:
            self.Wr = xavier((out_ch, in_ch), in_ch)
            self.br = np.zeros(out_ch, np.float32)
            self.dWr = np.zeros_like(self.Wr)
            self.dbr = np.zeros_like(self.br)

        # 创建参数对应的优化器
        self.opt_W = make_opt(self.W.shape)
        self.opt_b = make_opt(self.b.shape)
        if self.use_proj:
            self.opt_Wr = make_opt(self.Wr.shape)
            self.opt_br = make_opt(self.br.shape)

        # 前向缓存
        self._x: np.ndarray | None = None
        self._pre_act: np.ndarray | None = None
        self.output: np.ndarray | None = None

    # ------------------------------------------------------------------
    def forward(self, x: np.ndarray) -> np.ndarray:
        """x: (in_ch, T) → output: (out_ch, T)"""
        self._x = x
        pre = dilated_causal_conv_fwd(x, self.W, self.b, self.dilation)
        self._pre_act = pre
        out = relu(pre)
        # 残差
        if self.use_proj:
            res = self.Wr @ x + self.br[:, None]   # (out_ch, T)
        else:
            res = x
        self.output = out + res
        return self.output

    # ------------------------------------------------------------------
    def backward(self, d_out: np.ndarray) -> np.ndarray:
        """d_out: (out_ch, T) → d_input: (in_ch, T)"""
        # 残差支路梯度
        if self.use_proj:
            # dWr, dbr, d_res_x
            self.dWr = d_out @ self._x.T        # (out_ch, in_ch)
            self.dbr = d_out.sum(axis=1)
            d_res_x  = self.Wr.T @ d_out        # (in_ch, T)
        else:
            d_res_x = d_out                     # (in_ch, T) 直接

        # 主卷积支路梯度（先过 ReLU 反向）
        d_relu = d_out * relu_grad(self._pre_act)   # (out_ch, T)
        dW, db, d_conv_x = dilated_causal_conv_bwd(
            self._x, self.W, d_relu, self.dilation
        )
        self.dW = dW
        self.db = db

        return d_res_x + d_conv_x

    # ------------------------------------------------------------------
    def update(self):
        self.opt_W.step(self.W, self.dW)
        self.opt_b.step(self.b, self.db)
        if self.use_proj:
            self.opt_Wr.step(self.Wr, self.dWr)
            self.opt_br.step(self.br, self.dbr)


# ======================================================================
# 输出线性层
# ======================================================================
class LinearLayer:
    def __init__(self, in_ch: int, out_ch: int):
        self.W  = xavier((out_ch, in_ch), in_ch)
        self.b  = np.zeros(out_ch, np.float32)
        self.dW = np.zeros_like(self.W)
        self.db = np.zeros_like(self.b)
        self.opt_W = make_opt(self.W.shape)
        self.opt_b = make_opt(self.b.shape)
        self._x: np.ndarray | None = None

    def forward(self, x: np.ndarray) -> np.ndarray:
        """x: (in_ch, T) → (out_ch, T)"""
        self._x = x
        return self.W @ x + self.b[:, None]

    def backward(self, d_out: np.ndarray) -> np.ndarray:
        """d_out: (out_ch, T) → d_input: (in_ch, T)"""
        self.dW = d_out @ self._x.T
        self.db = d_out.sum(axis=1)
        return self.W.T @ d_out

    def update(self):
        self.opt_W.step(self.W, self.dW)
        self.opt_b.step(self.b, self.db)


# ======================================================================
# TCN 网络
# ======================================================================
class TCN:
    def __init__(self):
        self.blocks: list[TCNBlock] = []
        for i, d in enumerate(DILATIONS):
            ic = INPUT_CH if i == 0 else HIDDEN_CH
            self.blocks.append(TCNBlock(ic, HIDDEN_CH, d))
        self.out_layer = LinearLayer(HIDDEN_CH, OUTPUT_CH)

    def forward(self, x: np.ndarray) -> np.ndarray:
        """x: (INPUT_CH, T) → (OUTPUT_CH, T)"""
        cur = x
        for blk in self.blocks:
            cur = blk.forward(cur)
        return self.out_layer.forward(cur)

    def backward(self, d_out: np.ndarray):
        """d_out: (OUTPUT_CH, T)"""
        d = self.out_layer.backward(d_out)
        for blk in reversed(self.blocks):
            d = blk.backward(d)

    def update(self):
        for blk in self.blocks:
            blk.update()
        self.out_layer.update()


# ======================================================================
# 数据生成
# ======================================================================
def gen_sine(length: int, freq: float = 5.0, sr: float = 200.0) -> np.ndarray:
    t = np.arange(length, dtype=np.float32)
    seq = np.sin(2 * math.pi * freq * t / sr).astype(np.float32)
    noise = (0.02 * np.random.randn(length)).astype(np.float32)
    return seq + noise

def make_sample(raw: np.ndarray, start: int):
    x = raw[np.newaxis, start : start + FRAME_LEN]          # (1, 48)
    y = raw[np.newaxis, start + 1 : start + FRAME_LEN + 1]  # (1, 48)
    return x, y


# ======================================================================
# 主训练循环
# ======================================================================
def main():
    rng_seed = int(__import__('time').time()) & 0xFFFF
    np.random.seed(rng_seed)

    raw_len = NUM_SAMPLES + FRAME_LEN + 1
    raw = gen_sine(raw_len)

    net = TCN()

    opt_name = "Adam" if USE_ADAM else f"SGD+Momentum(mom={MOMENTUM})"
    print("========================================", flush=True)
    print(f"  TCN 训练开始  (FRAME_LEN={FRAME_LEN}, LAYERS={NUM_LAYERS})", flush=True)
    print(f"  dilation: 1,2,4,8  K={KERNEL_SIZE}  HIDDEN={HIDDEN_CH}", flush=True)
    print(f"  Optimizer: {opt_name}  (lr={LR})", flush=True)
    print("========================================", flush=True)

    for epoch in range(1, EPOCHS + 1):
        epoch_loss = 0.0
        for s in range(NUM_SAMPLES):
            x, y = make_sample(raw, s)
            pred  = net.forward(x)
            loss  = mse_loss(pred, y)
            epoch_loss += loss
            d_pred = mse_grad(pred, y)
            net.backward(d_pred)
            net.update()

        if epoch % PRINT_EVERY == 0:
            avg = epoch_loss / NUM_SAMPLES
            print(f"Epoch [{epoch:4d}/{EPOCHS}]  avg_loss = {avg:.6f}", flush=True)

    print("========================================", flush=True)
    print("  训练完成", flush=True)

    # ------ 推理验证（全部 FRAME_LEN 步）------
    x0, y0 = make_sample(raw, 0)
    pred0   = net.forward(x0)

    print(f"\n[推理验证] 全部 {FRAME_LEN} 个时间步:", flush=True)
    print(f"  {'t':<8}  {'pred':<10}  {'target':<10}", flush=True)
    for t in range(FRAME_LEN):
        print(f"  {t:<8d}  {float(pred0[0, t]):<10.4f}  {float(y0[0, t]):<10.4f}",
              flush=True)


if __name__ == "__main__":
    main()
