/* loss.h – 损失函数：MSE */
#ifndef LOSS_H
#define LOSS_H

/*
 * 均方误差损失（Mean Squared Error）
 *   L = (1/n) * sum_i (pred[i] - target[i])^2
 */
float mse_loss(const float *pred, const float *target, int n);

/*
 * MSE 对预测值的梯度
 *   dL/d_pred[i] = 2 * (pred[i] - target[i]) / n
 * 结果写入 d_pred[]
 */
void mse_grad(const float *pred, const float *target,
              float *d_pred, int n);

#endif /* LOSS_H */
