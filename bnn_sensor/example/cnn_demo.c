/*
 * 小型 CNN 推理 + 反向验证 (前向计时), 验证 conv2d/pool/flatten/dense 配合.
 *  Input(1, 1, 8, 8) -> Conv(8 ch, k=3, p=1) -> ReLU -> MaxPool(2)
 *                    -> Conv(16ch, k=3, p=1) -> ReLU -> AvgPool(2)
 *                    -> Flatten -> Dense(3)
 */
#include "bnn_graph/bnn_graph.h"
#include "bnn_utils/bnn_loss.h"
#include "bnn_utils/bnn_log.h"
#include "bnn_utils/bnn_mem.h"
#include "bnn_utils/bnn_workspace.h"
#include <stdio.h>
#include <time.h>

int main(void) {
    bnn_layers_init_all();

    bnn_graph_t *g = bnn_graph_create();
    int in_shape[4] = { 4, 1, 8, 8 };
    int x = bnn_graph_add_input(g, 4, in_shape);

    bnn_layer_cfg_t c1 = { .in_channels = 1, .out_channels = 8, .kernel = 3, .stride = 1, .padding = 1 };
    int n = bnn_graph_add_layer(g, "conv2d", &c1, &x, 1);
    bnn_layer_cfg_t a1 = { .activation = 1 };
    n = bnn_graph_add_layer(g, "activation", &a1, &n, 1);
    bnn_layer_cfg_t p1 = { .kernel = 2, .stride = 2, .activation = 0 };
    n = bnn_graph_add_layer(g, "pool2d", &p1, &n, 1);

    bnn_layer_cfg_t c2 = { .in_channels = 8, .out_channels = 16, .kernel = 3, .stride = 1, .padding = 1 };
    n = bnn_graph_add_layer(g, "conv2d", &c2, &n, 1);
    n = bnn_graph_add_layer(g, "activation", &a1, &n, 1);
    bnn_layer_cfg_t p2 = { .kernel = 2, .stride = 2, .activation = 1 };
    n = bnn_graph_add_layer(g, "pool2d", &p2, &n, 1);

    n = bnn_graph_add_layer(g, "flatten", NULL, &n, 1);
    bnn_layer_cfg_t fc = { .in_features = 16 * 2 * 2, .out_features = 3 };
    n = bnn_graph_add_layer(g, "dense", &fc, &n, 1);
    bnn_graph_set_output(g, n);

    bnn_optimizer_t *opt = bnn_optimizer_adam(0.001f, 0.9f, 0.999f, 1e-8f);
    bnn_graph_collect_params(g, opt);
    BNN_LOGI("CNN params: %zu", bnn_graph_total_params(g));

    static float Xin[4 * 1 * 8 * 8];
    static float Y[4 * 3];
    for (int i = 0; i < 4*64; ++i) Xin[i] = (float)((i * 17) % 7) / 7.f - 0.5f;
    for (int b = 0; b < 4; ++b) { for (int k = 0; k < 3; ++k) Y[b*3+k] = 0.f; Y[b*3 + (b%3)] = 1.f; }

    float gbuf[4 * 3];

    clock_t t0 = clock();
    for (int ep = 0; ep < 100; ++ep) {
        bnn_ws_reset(NULL);
        bnn_optimizer_zero_grad(opt);
        bnn_graph_feed_input(g, 0, Xin, 4);
        bnn_tensor_t *y = bnn_graph_forward(g);
        float loss = bnn_loss_softmax_ce((const float *)y->data, Y, gbuf, 4, 3);
        bnn_graph_backward(g, gbuf);
        bnn_optimizer_step(opt);
        if (ep % 10 == 0) BNN_LOGI("ep %3d  loss=%.4f", ep, loss);
    }
    double dt = (double)(clock() - t0) / CLOCKS_PER_SEC;
    BNN_LOGI("100 iters took %.3f s  (peak mem=%zu, ws=%zu)",
             dt, bnn_mem_peak(), bnn_ws_peak(NULL));

    bnn_optimizer_free(opt);
    bnn_graph_destroy(g);
    bnn_workspace_destroy(bnn_workspace_default());
    return 0;
}
