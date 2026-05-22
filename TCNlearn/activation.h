/* activation.h – 激活函数：ReLU 及其导数 */
#ifndef ACTIVATION_H
#define ACTIVATION_H

/*
 * ReLU: f(x) = max(0, x)
 * 导数:  f'(x) = (x > 0) ? 1 : 0
 */
float relu(float x);
float relu_deriv(float x);

/*
 * 对长度为 n 的向量批量单元应用 ReLU。
 * pre_act : 卷积后的区活前値（略称 z）
 * out     : 输出 a = ReLU(z)
 */
void relu_forward(const float *pre_act, float *out, int n);

/*
 * ReLU 反向传播。
 * pre_act : 前向时缓存的区活前値 z
 * d_out   : 来自上游的梯度 dL/da
 * d_in    : 输出 dL/dz = dL/da * f'(z)
 */
void relu_backward(const float *pre_act, const float *d_out, float *d_in, int n);

#endif /* ACTIVATION_H */
