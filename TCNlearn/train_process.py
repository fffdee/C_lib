"""
train_process.py – 管理训练子进程（C exe 或 Python 脚本），后台线程读取 stdout，
解析训练日志后通过 Qt 信号发送给 GUI。

支持两种启动方式：
  start(exe_path)          → 运行 C 编译的 tcn_train.exe
  start_python(script_path)→ 运行 tcn_train_py.py（当前 Python 解释器）

解析规则：
  Epoch [ 100/2000]  avg_loss = 0.001234
  → epoch_received(epoch:int, total:int, loss:float)

  [推理验证] ...（之后 48 行 "  t  pred  target"）
  → inference_received(ts:list, preds:list, targets:list)

  其余任意行
  → log_received(line:str)
"""

import re
import subprocess
import sys
import threading

from PyQt5.QtCore import QObject, pyqtSignal


# 正则：匹配 Epoch 行
_RE_EPOCH = re.compile(
    r"Epoch\s*\[\s*(\d+)\s*/\s*(\d+)\s*\]\s+avg_loss\s*=\s*([\d.eE+\-]+)"
)
# 正则：匹配推理数据行  "  0    0.1234    0.5678"
_RE_INFER = re.compile(r"^\s+(\d+)\s+([\d.\-eE+]+)\s+([\d.\-eE+]+)\s*$")


class TrainProcess(QObject):
    """在独立线程中运行训练进程并解析 stdout。"""

    # 信号定义
    epoch_received     = pyqtSignal(int, int, float)   # (epoch, total, loss)
    inference_received = pyqtSignal(list, list, list)  # (ts, preds, targets)
    log_received       = pyqtSignal(str)               # 原始日志行
    started            = pyqtSignal()
    finished           = pyqtSignal(int)               # 退出码

    def __init__(self, parent=None):
        super().__init__(parent)
        self._proc: subprocess.Popen | None = None
        self._thread: threading.Thread | None = None
        self._stop_flag = threading.Event()

    # ------------------------------------------------------------------
    # 公开接口
    # ------------------------------------------------------------------
    def start(self, exe_path: str):
        """启动 C 编译的可执行文件。"""
        self._launch([exe_path], exe_path)

    def start_python(self, script_path: str):
        """用当前 Python 解释器启动 Python 训练脚本。"""
        self._launch([sys.executable, "-u", script_path], script_path)

    def stop(self):
        """强制终止训练进程。"""
        self._stop_flag.set()
        if self._proc is not None:
            self._proc.terminate()

    def is_running(self) -> bool:
        return self._proc is not None and self._proc.poll() is None

    # ------------------------------------------------------------------
    # 内部：统一启动
    # ------------------------------------------------------------------
    def _launch(self, cmd: list, label: str):
        if self._proc is not None:
            return
        self._stop_flag.clear()
        try:
            self._proc = subprocess.Popen(
                cmd,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                bufsize=1,
                text=True,
                encoding="utf-8",
                errors="replace",
            )
        except FileNotFoundError:
            self.log_received.emit(f"[ERROR] 找不到：{label}")
            return
        self._thread = threading.Thread(target=self._reader, daemon=True)
        self._thread.start()
        self.started.emit()

    # ------------------------------------------------------------------
    # 内部：后台读取线程
    # ------------------------------------------------------------------
    def _reader(self):
        infer_mode = False
        ts, preds, targets = [], [], []

        for line in self._proc.stdout:
            if self._stop_flag.is_set():
                break

            line = line.rstrip("\n\r")
            self.log_received.emit(line)

            # ---- 推理验证开始标志 ----
            if "推理验证" in line or "Inference" in line.lower():
                infer_mode = True
                ts, preds, targets = [], [], []
                continue

            # ---- 推理数据行 ----
            if infer_mode:
                m = _RE_INFER.match(line)
                if m:
                    ts.append(int(m.group(1)))
                    preds.append(float(m.group(2)))
                    targets.append(float(m.group(3)))
                else:
                    if ts:   # 数据块结束
                        infer_mode = False
                        self.inference_received.emit(ts, preds, targets)
                continue

            # ---- Epoch 行 ----
            m = _RE_EPOCH.search(line)
            if m:
                self.epoch_received.emit(
                    int(m.group(1)), int(m.group(2)), float(m.group(3))
                )

        # 进程结束后若推理数据还未 emit（最后一块）
        if infer_mode and ts:
            self.inference_received.emit(ts, preds, targets)

        exit_code = self._proc.wait()
        self._proc = None
        self.finished.emit(exit_code)


