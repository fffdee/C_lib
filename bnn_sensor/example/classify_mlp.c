/*
 * 分类示例: 3 类合成数据 (高斯簇), MLP 2->32->BN->ReLU->Dropout->32->3
 * 训练演示:
 *   - DataLoader (shuffle + batch)
 *   - AdamW + Cosine LR Scheduler
 *   - Softmax-CE 损失 + accuracy 指标
 *   - 保存/加载权重
 */
#include "bnn_graph/bnn_graph.h"
#include "bnn_utils/bnn_loss.h"
#include "bnn_utils/bnn_metric.h"
#include "bnn_utils/bnn_log.h"
#include "bnn_utils/bnn_mem.h"
#include "bnn_utils/bnn_workspace.h"
#include "bnn_utils/bnn_dataloader.h"
#include "bnn_utils/bnn_dataset.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define N_SAMPLES 600
#define N_CLASS   3
#define FEAT_DIM  2
#define BATCH     32
#define EPOCHS    40
#define HIDDEN    32

/* 生成 3 高斯簇 */
static void gen_data(float *X, float *Y, int n) {
    static const float centers[3][2] = { {-2, -2}, {2, -2}, {0, 2} };
    unsigned int s = 1234;
    for (int i = 0; i < n; ++i) {
        s = s * 1664525u + 1013904223u; float u1 = ((s>>8)&0xFFFFFF)/(float)0x1000000;
        s = s * 1664525u + 1013904223u; float u2 = ((s>>8)&0xFFFFFF)/(float)0x1000000;
        if (u1 < 1e-7f) u1 = 1e-7f;
        float r = sqrtf(-2.f * logf(u1));
        float g1 = r * cosf(6.2831853f * u2);
        float g2 = r * sinf(6.2831853f * u2);
        int c = i % N_CLASS;
        X[i*FEAT_DIM+0] = centers[c][0] + g1 * 0.6f;
        X[i*FEAT_DIM+1] = centers[c][1] + g2 * 0.6f;
        for (int k = 0; k < N_CLASS; ++k) Y[i*N_CLASS+k] = (k == c) ? 1.f : 0.f;
    }
}

int main(void) {
    bnn_layers_init_all();

    /* ---- 数据 ---- */
    static float X[N_SAMPLES * FEAT_DIM];
    static float Y[N_SAMPLES * N_CLASS];
    gen_data(X, Y, N_SAMPLES);
    bnn_dataset_t ds = { .x = X, .y = Y, .num = N_SAMPLES, .feat_dim = FEAT_DIM, .label_dim = N_CLASS };
    bnn_dataloader_t dl;
    bnn_dataloader_init(&dl, &ds, BATCH, 1, 42);

    /* ---- 构图 ----
     * Input(BATCH, 2) -> Dense(32) -> BN -> ReLU -> Dropout(0.2) -> Dense(N_CLASS) [logits]
     */
    bnn_graph_t *g = bnn_graph_create();
    int in_shape[2] = { BATCH, FEAT_DIM };
    int x_id = bnn_graph_add_input(g, 2, in_shape);

    bnn_layer_cfg_t fc1 = { .in_features = FEAT_DIM, .out_features = HIDDEN };
    int h1 = bnn_graph_add_layer(g, "dense", &fc1, &x_id, 1);

    bnn_layer_cfg_t bn = { .in_features = HIDDEN, .param = 0.1f, .activation = 0 /*train*/ };
    int b1 = bnn_graph_add_layer(g, "batchnorm1d", &bn, &h1, 1);

    bnn_layer_cfg_t act = { .activation = 1 };
    int r1 = bnn_graph_add_layer(g, "activation", &act, &b1, 1);

    bnn_layer_cfg_t dp = { .param = 0.2f, .activation = 0 };
    int d1 = bnn_graph_add_layer(g, "dropout", &dp, &r1, 1);

    bnn_layer_cfg_t fc2 = { .in_features = HIDDEN, .out_features = N_CLASS };
    int logits = bnn_graph_add_layer(g, "dense", &fc2, &d1, 1);

    bnn_graph_set_output(g, logits);

    BNN_LOGI("graph: %d layers, %zu params",
             bnn_graph_num_layers(g), bnn_graph_total_params(g));

    /* ---- Optimizer + LR Scheduler ---- */
    bnn_optimizer_t *opt = bnn_optimizer_adamw(0.01f, 0.9f, 0.999f, 1e-8f, 1e-4f);
    bnn_graph_collect_params(g, opt);
    bnn_lr_scheduler_t sched;
    bnn_lr_init_cosine(&sched, 0.01f, EPOCHS, 1e-4f);

    /* ---- Training ---- */
    float xbuf[BATCH * FEAT_DIM];
    float ybuf[BATCH * N_CLASS];
    float gbuf[BATCH * N_CLASS];

    for (int ep = 0; ep < EPOCHS; ++ep) {
        bnn_dataloader_reset(&dl);
        bnn_lr_step(&sched, opt, ep);

        double loss_sum = 0; double acc_sum = 0; int steps = 0, samples = 0;
        int n;
        while ((n = bnn_dataloader_next(&dl, xbuf, ybuf)) > 0) {
            if (n != BATCH) continue;  /* 简化: 跳过不足一 batch */

            bnn_ws_reset(NULL);
            bnn_optimizer_zero_grad(opt);

            bnn_graph_feed_input(g, 0, xbuf, BATCH);
            bnn_tensor_t *y = bnn_graph_forward(g);
            float loss = bnn_loss_softmax_ce((const float *)y->data, ybuf,
                                             gbuf, BATCH, N_CLASS);
            float acc = bnn_metric_accuracy((const float *)y->data, ybuf, BATCH, N_CLASS);
            bnn_graph_backward(g, gbuf);
            bnn_optimizer_step(opt);

            loss_sum += loss; acc_sum += acc; steps++; samples += n;
        }
        BNN_LOGI("epoch %2d  lr=%.5f  loss=%.4f  acc=%.3f  (%d samples)",
                 ep, bnn_optimizer_get_lr(opt),
                 loss_sum / steps, acc_sum / steps, samples);
    }

    /* ---- 保存 + 重载验证 ---- */
    bnn_graph_save_weights(g, "model.bin");
    bnn_graph_load_weights(g, "model.bin");

    /* ---- 推理: 用前 BATCH 个样本 ---- */
    bnn_graph_feed_input(g, 0, X, BATCH);
    bnn_tensor_t *y = bnn_graph_forward(g);
    float acc = bnn_metric_accuracy((const float *)y->data, Y, BATCH, N_CLASS);
    printf("\n[Eval] first %d samples acc = %.3f\n", BATCH, acc);

    BNN_LOGI("mem used=%zu peak=%zu | ws peak=%zu",
             bnn_mem_used(), bnn_mem_peak(), bnn_ws_peak(NULL));

    bnn_dataloader_free(&dl);
    bnn_optimizer_free(opt);
    bnn_graph_destroy(g);
    bnn_workspace_destroy(bnn_workspace_default());
    return 0;
}
