/* activation.c */
#include "activation.h"

float relu(float x) {
    return x > 0.0f ? x : 0.0f;
}

float relu_deriv(float x) {
    return x > 0.0f ? 1.0f : 0.0f;
}

void relu_forward(const float *pre_act, float *out, int n) {
    for (int i = 0; i < n; i++)
        out[i] = relu(pre_act[i]);
}

void relu_backward(const float *pre_act, const float *d_out, float *d_in, int n) {
    for (int i = 0; i < n; i++)
        d_in[i] = d_out[i] * relu_deriv(pre_act[i]);
}
