/*
 * 示例: 用 BNN 框架训练 XOR (2 -> 8 -> 1, sigmoid 输出, MSE loss)
 */
#include "bnn_graph/bnn_graph.h"
#include "bnn_utils/bnn_loss.h"
#include "bnn_utils/bnn_log.h"
#include "bnn_utils/bnn_mem.h"
#include <stdio.h>

int main(void) {
    bnn_layers_init_all();  /* 非 GCC 平台必需; GCC 上是 no-op */

    /* 数据集 */
    static const float X[4][2] = { {0,0}, {0,1}, {1,0}, {1,1} };
    static const float Y[4][1] = { {0},   {1},   {1},   {0}   };

    /* 构图 */
    bnn_graph_t *g = bnn_graph_create();
    int in_shape[2] = { 4, 2 };
    int in_id = bnn_graph_add_input(g, 2, in_shape);

    bnn_layer_cfg_t fc1 = { .in_features = 2, .out_features = 8 };
    int fc1_id = bnn_graph_add_layer(g, "dense", &fc1, &in_id, 1);

    bnn_layer_cfg_t act1 = { .activation = 1 /* relu */ };
    int a1_id = bnn_graph_add_layer(g, "activation", &act1, &fc1_id, 1);

    bnn_layer_cfg_t fc2 = { .in_features = 8, .out_features = 1 };
    int fc2_id = bnn_graph_add_layer(g, "dense", &fc2, &a1_id, 1);

    bnn_layer_cfg_t act2 = { .activation = 2 /* sigmoid */ };
    int out_id = bnn_graph_add_layer(g, "activation", &act2, &fc2_id, 1);

    bnn_graph_set_output(g, out_id);

    /* Optimizer */
    bnn_optimizer_t *opt = bnn_optimizer_adam(0.05f, 0.9f, 0.999f, 1e-8f);
    bnn_graph_collect_params(g, opt);

    /* 训练 */
    float grad_buf[4];
    bnn_graph_feed_input(g, 0, &X[0][0], 4);

    for (int ep = 0; ep < 2000; ++ep) {
        bnn_optimizer_zero_grad(opt);
        bnn_tensor_t *y = bnn_graph_forward(g);
        float loss = bnn_loss_mse((const float *)y->data, &Y[0][0], grad_buf, 4);
        bnn_graph_backward(g, grad_buf);
        bnn_optimizer_step(opt);
        if (ep % 200 == 0) BNN_LOGI("epoch %4d  loss=%.6f", ep, loss);
    }

    /* 推理 */
    bnn_tensor_t *y = bnn_graph_forward(g);
    const float *yp = (const float *)y->data;
    printf("\n[XOR predictions]\n");
    for (int i = 0; i < 4; ++i) {
        printf("  %g xor %g -> %.4f (expect %g)\n",
               X[i][0], X[i][1], yp[i], Y[i][0]);
    }
    BNN_LOGI("mem used=%zu peak=%zu", bnn_mem_used(), bnn_mem_peak());

    bnn_optimizer_free(opt);
    bnn_graph_destroy(g);
    return 0;
}
