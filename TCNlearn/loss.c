/* loss.c */
#include "loss.h"

float mse_loss(const float *pred, const float *target, int n) {
    float sum = 0.0f;
    for (int i = 0; i < n; i++) {
        float diff = pred[i] - target[i];
        sum += diff * diff;
    }
    return sum / (float)n;
}

void mse_grad(const float *pred, const float *target,
              float *d_pred, int n) {
    float inv_n = 2.0f / (float)n;
    for (int i = 0; i < n; i++)
        d_pred[i] = inv_n * (pred[i] - target[i]);
}
