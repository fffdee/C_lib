/* tcn_train.c �?TCN 训练示例
 *
 * 任务：单通道正弦波单步预�?
 *   输入  x[0..47]   => 帧数�?48 个时间步
 *   目标  y = x[1..48] (向前偏移一�?
 *
 * 训练配置�?
 *   批大�? = 1（逐样�?SGD�?
 *   epochs  = 2000
 *   lr      = 0.001
 *   momentum= 0.9
 */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>

#include "tcn.h"
#include "loss.h"
#include "utils.h"

/* ---- 超参�?---- */
#define NUM_SAMPLES  200    /* 合成序列长度（帧数） */
#define EPOCHS       2000
#define LR           0.001f
#define MOMENTUM     0.9f
#define PRINT_EVERY  10     /* 每隔多少 epoch 打印一次（供上位机实时解析） */

/* ================================================================
 * 生成正弦序列数据
 *   seq[i] = sin(2π * freq * i / sample_rate) + noise
 * ================================================================ */
static void gen_sine(float *seq, int len, float freq, float sr)
{
    for (int i = 0; i < len; i++) {
        seq[i] = sinf(2.0f * 3.14159265f * freq * (float)i / sr);
        /* 加少量高斯噪声（Box-Muller 近似�?*/
        float u = ((float)rand() / (float)RAND_MAX) + 1e-7f;
        float v = (float)rand() / (float)RAND_MAX;
        float noise = 0.02f * sqrtf(-2.0f * logf(u)) * cosf(2.0f * 3.14159265f * v);
        seq[i] += noise;
    }
}

/* ================================================================
 * 构造一个训练样�?
 *   raw[start .. start+FRAME_LEN-1]  �?input  [INPUT_CH * FRAME_LEN]
 *   raw[start+1.. start+FRAME_LEN]   �?target [OUTPUT_CH * FRAME_LEN]
 * ================================================================ */
static void make_sample(const float *raw, int start,
                        float *input, float *target)
{
    for (int t = 0; t < FRAME_LEN; t++) {
        input[t]  = raw[start + t];
        target[t] = raw[start + t + 1];
    }
}

/* ================================================================
 * main
 * ================================================================ */
int main(void)
{
    srand((unsigned int)time(NULL));

    /* ----- 生成原始序列 ----- */
    int raw_len = NUM_SAMPLES + FRAME_LEN + 1;
    float *raw = alloc_float(raw_len);
    gen_sine(raw, raw_len, 5.0f, 200.0f); /* 5 Hz, 200 Hz 采样�?*/

    /* ----- 建立网络与优化器 ----- */
    TCN  *net   = tcn_create();
    Optimizer **gsds  = tcn_create_optimizers(net, LR, MOMENTUM);

    /* ----- 分配样本缓冲 ----- */
    float *input   = alloc_float(INPUT_CH  * FRAME_LEN); /* [1 * 48] */
    float *target  = alloc_float(OUTPUT_CH * FRAME_LEN); /* [1 * 48] */
    float *d_pred  = alloc_float(OUTPUT_CH * FRAME_LEN); /* 损失梯度 */

    printf("========================================\n");
    printf("  TCN 训练开�? (FRAME_LEN=%d, LAYERS=%d)\n", FRAME_LEN, NUM_LAYERS);
    printf("  dilation: 1,2,4,8  K=%d  HIDDEN=%d\n", KERNEL_SIZE, HIDDEN_CH);
#if USE_ADAM
    printf("  Optimizer: Adam  (lr=%.4f)\n", (float)LR);
#else
    printf("  Optimizer: SGD+Momentum  (lr=%.4f, mom=%.2f)\n", (float)LR, (float)MOMENTUM);
#endif
printf("========================================\n");

    /* ----- 训练循环 ----- */
    for (int epoch = 0; epoch < EPOCHS; epoch++) {
        double epoch_loss = 0.0;

        for (int s = 0; s < NUM_SAMPLES; s++) {
            /* 构造样�?*/
            make_sample(raw, s, input, target);

            /* 前向传播 */
            tcn_forward(net, input);

            /* 计算损失 */
            float loss = mse_loss(net->output, target, OUTPUT_CH * FRAME_LEN);
            epoch_loss += (double)loss;

            /* 损失对预测值的梯度 */
            mse_grad(net->output, target, d_pred, OUTPUT_CH * FRAME_LEN);

            /* 反向传播 */
            tcn_backward(net, d_pred);

            /* 参数更新 */
            tcn_update(net, gsds);
        }

        if ((epoch + 1) % PRINT_EVERY == 0) {
            printf("Epoch [%4d/%4d]  avg_loss = %.6f\n",
                   epoch + 1, EPOCHS,
                   (float)(epoch_loss / NUM_SAMPLES));
            fflush(stdout);  /* 确保上位机能实时读取 */
        }
    }

    printf("========================================\n");
    printf("  训练完成\n");

    /* ----- 简单推理验�?----- */
    make_sample(raw, 0, input, target);
    tcn_forward(net, input);

    printf("\n[推理验证] 全部 %d 个时间步:\n", FRAME_LEN);
    printf("  %-8s  %-10s  %-10s\n", "t", "pred", "target");
    for (int t = 0; t < FRAME_LEN; t++)
        printf("  %-8d  %-10.4f  %-10.4f\n", t,
               net->output[t], target[t]);
    fflush(stdout);

    /* ----- 释放资源 ----- */
    free(raw);
    free(input);
    free(target);
    free(d_pred);
    tcn_free_optimizers(gsds);
    tcn_free(net);

    return 0;
}
