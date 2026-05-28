#include "bnn_layer/bnn_layer.h"
#include "bnn_op/bnn_op.h"
#include "bnn_utils/bnn_mem.h"
#include "bnn_utils/bnn_log.h"
#include <math.h>
#include <string.h>

/*
 * 激活层: 0:identity 1:relu 2:sigmoid 3:tanh
 * 设计为单独的 layer, 便于在计算图中复用.
 */
typedef struct {
    bnn_layer_t base;
    int kind;
} act_t;

static bnn_layer_t *act_create(const bnn_layer_cfg_t *cfg);
static void         act_destroy(bnn_layer_t *self);
static void         act_infer(bnn_layer_t *self, const int *is, int in, int *os, int *on);
static bnn_tensor_t*act_forward(bnn_layer_t *self, bnn_tensor_t **inputs, int n_in);
static void         act_backward(bnn_layer_t *self, bnn_tensor_t **inputs, int n_in,
                                 const float *dy, float **dx);
static bnn_layer_param_ref_t *act_params(bnn_layer_t *self) { (void)self; return NULL; }

static const bnn_layer_vtbl_t act_vtbl = {
    .create = act_create, .destroy = act_destroy, .infer_shape = act_infer,
    .forward = act_forward, .backward = act_backward, .params = act_params,
};

BNN_REGISTER_LAYER(activation, &act_vtbl)

static bnn_layer_t *act_create(const bnn_layer_cfg_t *cfg) {
    act_t *a = (act_t *)bnn_calloc(1, sizeof(*a));
    if (!a) return NULL;
    a->base.vtbl = &act_vtbl;
    a->kind = cfg ? cfg->activation : 1;
    return &a->base;
}
static void act_destroy(bnn_layer_t *self) {
    if (!self) return;
    if (self->cached_output) bnn_tensor_release(self->cached_output);
    bnn_free(self);
}
static void act_infer(bnn_layer_t *self, const int *is, int in, int *os, int *on) {
    (void)self;
    for (int i = 0; i < in; ++i) os[i] = is[i];
    *on = in;
}
static bnn_tensor_t *act_forward(bnn_layer_t *self, bnn_tensor_t **inputs, int n_in) {
    (void)n_in;
    act_t *a = (act_t *)self;
    bnn_tensor_t *x = inputs[0];
    if (self->cached_output && self->cached_output->numel != x->numel) {
        bnn_tensor_release(self->cached_output); self->cached_output = NULL;
    }
    if (!self->cached_output) {
        self->cached_output = bnn_tensor_create(BNN_DTYPE_F32, x->ndim, x->shape);
        if (!self->cached_output) return NULL;
    }
    self->cached_input = x;
    const float *xp = (const float *)x->data;
    float *yp = (float *)self->cached_output->data;
    size_t n = x->numel;
    switch (a->kind) {
        case 1: BNN_OP()->relu(xp, yp, n); break;
        case 2: BNN_OP()->sigmoid(xp, yp, n); break;
        case 3: BNN_OP()->tanh(xp, yp, n); break;
        default: memcpy(yp, xp, n * sizeof(float)); break;
    }
    return self->cached_output;
}
static void act_backward(bnn_layer_t *self, bnn_tensor_t **inputs, int n_in,
                         const float *dy, float **dx) {
    (void)n_in;
    if (!dx || !dx[0]) return;
    act_t *a = (act_t *)self;
    bnn_tensor_t *x = inputs[0];
    const float *xp = (const float *)x->data;
    const float *yp = (const float *)self->cached_output->data;
    float *dxp = dx[0];
    size_t n = x->numel;
    switch (a->kind) {
        case 1: BNN_OP()->relu_grad(xp, dy, dxp, n); break;
        case 2: for (size_t i = 0; i < n; ++i) dxp[i] = dy[i] * yp[i] * (1.f - yp[i]); break;
        case 3: for (size_t i = 0; i < n; ++i) dxp[i] = dy[i] * (1.f - yp[i] * yp[i]); break;
        default: memcpy(dxp, dy, n * sizeof(float)); break;
    }
}
