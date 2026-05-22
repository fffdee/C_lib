/* tcn.c �?TCN 前向 / 反向传播实现
 *
 * 层编�?  in_ch      out_ch     dilation
 *   0     INPUT_CH  HIDDEN_CH     1
 *   1    HIDDEN_CH  HIDDEN_CH     2
 *   2    HIDDEN_CH  HIDDEN_CH     4
 *   3    HIDDEN_CH  HIDDEN_CH     8
 */
#include "tcn.h"
#include "activation.h"
#include "utils.h"
#include <math.h>
#include <stdio.h>

/* dilation �?*/
const int TCN_DILATIONS[NUM_LAYERS] = {1, 2, 4, 8};

/* ================================================================
 * 辅助：dilated causal conv 前向
 *   input  [in_ch * T]
 *   W      [out_ch * in_ch * K]
 *   b      [out_ch]
 *   out    [out_ch * T]   (写入，不累加)
 * ================================================================ */
static void dilated_causal_conv_forward(
        const float *input, int in_ch,
        const float *W, const float *b, int out_ch,
        int dilation, float *out, int T)
{
    for (int oc = 0; oc < out_ch; oc++) {
        for (int t = 0; t < T; t++) {
            float acc = b[oc];
            for (int ic = 0; ic < in_ch; ic++) {
                for (int k = 0; k < KERNEL_SIZE; k++) {
                    int src = t - (KERNEL_SIZE - 1 - k) * dilation;
                    float x = (src >= 0) ? input[ic * T + src] : 0.0f;
                    acc += W[oc * (in_ch * KERNEL_SIZE) + ic * KERNEL_SIZE + k] * x;
                }
            }
            out[oc * T + t] = acc;
        }
    }
}

/* ================================================================
 * 辅助：dilated causal conv 反向
 *   d_out   [out_ch * T]  �?来自上游的梯�?
 *   input   [in_ch * T]   �?前向缓存
 *   dW      [out_ch * in_ch * K]  += 累加
 *   db      [out_ch]              += 累加
 *   d_input [in_ch * T]           += 累加
 * ================================================================ */
static void dilated_causal_conv_backward(
        const float *d_out, int out_ch,
        const float *input, int in_ch,
        const float *W,
        float *dW, float *db,
        float *d_input,
        int dilation, int T)
{
    for (int oc = 0; oc < out_ch; oc++) {
        for (int t = 0; t < T; t++) {
            float g = d_out[oc * T + t];
            /* bias 梯度 */
            db[oc] += g;
            for (int ic = 0; ic < in_ch; ic++) {
                for (int k = 0; k < KERNEL_SIZE; k++) {
                    int src = t - (KERNEL_SIZE - 1 - k) * dilation;
                    float x = (src >= 0) ? input[ic * T + src] : 0.0f;
                    /* 权重梯度 */
                    dW[oc * (in_ch * KERNEL_SIZE) + ic * KERNEL_SIZE + k] += g * x;
                    /* 输入梯度 */
                    if (src >= 0 && d_input)
                        d_input[ic * T + src] +=
                            g * W[oc * (in_ch * KERNEL_SIZE) + ic * KERNEL_SIZE + k];
                }
            }
        }
    }
}

/* ================================================================
 * 辅助�?x1 conv 前向 (out = W_res * in + b_res)
 *   W_res [out_ch * in_ch]
 * ================================================================ */
static void conv1x1_forward(
        const float *input, int in_ch,
        const float *W_res, const float *b_res, int out_ch,
        float *out, int T)
{
    for (int oc = 0; oc < out_ch; oc++) {
        for (int t = 0; t < T; t++) {
            float acc = b_res[oc];
            for (int ic = 0; ic < in_ch; ic++)
                acc += W_res[oc * in_ch + ic] * input[ic * T + t];
            out[oc * T + t] = acc;
        }
    }
}

/* ================================================================
 * 辅助�?x1 conv 反向
 * ================================================================ */
static void conv1x1_backward(
        const float *d_out, int out_ch,
        const float *input, int in_ch,
        const float *W_res,
        float *dW_res, float *db_res,
        float *d_input, int T)
{
    for (int oc = 0; oc < out_ch; oc++) {
        for (int t = 0; t < T; t++) {
            float g = d_out[oc * T + t];
            db_res[oc] += g;
            for (int ic = 0; ic < in_ch; ic++) {
                dW_res[oc * in_ch + ic] += g * input[ic * T + t];
                if (d_input)
                    d_input[ic * T + t] += g * W_res[oc * in_ch + ic];
            }
        }
    }
}

/* ================================================================
 *  TCNBlock 前向
 *    input_data [in_ch  * T]  �?本块输入（由外部保持生命期）
 *    block->output 写出 [out_ch * T]
 * ================================================================ */
static void block_forward(TCNBlock *blk, const float *input_data)
{
    blk->input_cache = input_data;
    int T    = FRAME_LEN;
    int oc   = blk->out_ch;
    int ic   = blk->in_ch;

    /* 1) dilated causal conv �?pre_act */
    dilated_causal_conv_forward(
        input_data, ic,
        blk->W, blk->b, oc,
        blk->dilation, blk->pre_act, T);

    /* 2) ReLU �?output (临时) */
    relu_forward(blk->pre_act, blk->output, oc * T);

    /* 3) 残差连接 */
    if (blk->W_res) {
        /* in_ch != out_ch，需�?1x1 投影 */
        float *proj = alloc_float(oc * T);
        conv1x1_forward(input_data, ic, blk->W_res, blk->b_res, oc, proj, T);
        for (int i = 0; i < oc * T; i++)
            blk->output[i] += proj[i];
        free(proj);
    } else {
        /* in_ch == out_ch，直接加 */
        for (int i = 0; i < oc * T; i++)
            blk->output[i] += input_data[i];
    }
}

/* ================================================================
 *  TCNBlock 反向
 *    d_out [out_ch * T]
 *    结果累加�?blk->dW / blk->db / blk->dW_res / blk->db_res
 *    blk->d_input 清零后重新填�?
 * ================================================================ */
static void block_backward(TCNBlock *blk, const float *d_out)
{
    int T  = FRAME_LEN;
    int oc = blk->out_ch;
    int ic = blk->in_ch;

    /* d_out �?穿过残差加法，两条路各拿一�?*/
    /* �?: 残差支路 */
    if (blk->W_res) {
        conv1x1_backward(d_out, oc, blk->input_cache, ic,
                         blk->W_res, blk->dW_res, blk->db_res,
                         blk->d_input, T);
    } else {
        /* 直接残差：d_input += d_out */
        for (int i = 0; i < ic * T; i++)
            blk->d_input[i] += d_out[i];
    }

    /* �?: 主卷积支路（先过 ReLU 反向�?*/
    float *d_relu = alloc_float(oc * T);
    relu_backward(blk->pre_act, d_out, d_relu, oc * T);

    dilated_causal_conv_backward(
        d_relu, oc,
        blk->input_cache, ic,
        blk->W,
        blk->dW, blk->db,
        blk->d_input,
        blk->dilation, T);

    free(d_relu);
}

/* ================================================================
 * TCN 创建
 * ================================================================ */
TCN *tcn_create(void)
{
    TCN *net = (TCN *)calloc(1, sizeof(TCN));
    if (!net) { fprintf(stderr, "[tcn] OOM\n"); exit(EXIT_FAILURE); }

    int T = FRAME_LEN;

    for (int l = 0; l < NUM_LAYERS; l++) {
        TCNBlock *blk = &net->blocks[l];
        blk->in_ch    = (l == 0) ? INPUT_CH : HIDDEN_CH;
        blk->out_ch   = HIDDEN_CH;
        blk->dilation = TCN_DILATIONS[l];

        int ic = blk->in_ch, oc = blk->out_ch;
        int Wsize = oc * ic * KERNEL_SIZE;

        /* Xavier scale */
        float scale = sqrtf(2.0f / (float)(ic * KERNEL_SIZE));

        blk->W  = alloc_float(Wsize);  fill_random(blk->W, Wsize, scale);
        blk->b  = alloc_float(oc);     fill_zeros(blk->b, oc);
        blk->dW = alloc_float(Wsize);
        blk->db = alloc_float(oc);

        if (ic != oc) {
            int Rsize = oc * ic;
            blk->W_res  = alloc_float(Rsize); fill_random(blk->W_res, Rsize, scale);
            blk->b_res  = alloc_float(oc);    fill_zeros(blk->b_res, oc);
            blk->dW_res = alloc_float(Rsize);
            blk->db_res = alloc_float(oc);
        }

        blk->pre_act = alloc_float(oc * T);
        blk->output  = alloc_float(oc * T);
        blk->d_input = alloc_float(ic * T);
    }

    /* 输出线性层 */
    OutLayer *out = &net->out;
    int Wsize = OUTPUT_CH * HIDDEN_CH;
    float scale = sqrtf(2.0f / (float)HIDDEN_CH);
    out->W       = alloc_float(Wsize); fill_random(out->W, Wsize, scale);
    out->b       = alloc_float(OUTPUT_CH); fill_zeros(out->b, OUTPUT_CH);
    out->dW      = alloc_float(Wsize);
    out->db      = alloc_float(OUTPUT_CH);
    out->d_input = alloc_float(HIDDEN_CH * T);

    net->output  = alloc_float(OUTPUT_CH * T);
    return net;
}

/* ================================================================
 * TCN 释放
 * ================================================================ */
void tcn_free(TCN *net)
{
    if (!net) return;
    for (int l = 0; l < NUM_LAYERS; l++) {
        TCNBlock *blk = &net->blocks[l];
        free(blk->W);  free(blk->b);
        free(blk->dW); free(blk->db);
        if (blk->W_res) {
            free(blk->W_res); free(blk->b_res);
            free(blk->dW_res); free(blk->db_res);
        }
        free(blk->pre_act); free(blk->output); free(blk->d_input);
    }
    free(net->out.W);  free(net->out.b);
    free(net->out.dW); free(net->out.db);
    free(net->out.d_input);
    free(net->output);
    free(net);
}

/* ================================================================
 * 前向传播
 * ================================================================ */
void tcn_forward(TCN *net, const float *input)
{
    int T = FRAME_LEN;
    const float *cur = input;

    for (int l = 0; l < NUM_LAYERS; l++) {
        block_forward(&net->blocks[l], cur);
        cur = net->blocks[l].output;
    }

    /* 输出线性层: output[oc * T] = W * last_hidden + b */
    OutLayer *out = &net->out;
    for (int oc = 0; oc < OUTPUT_CH; oc++) {
        for (int t = 0; t < T; t++) {
            float acc = out->b[oc];
            for (int ic = 0; ic < HIDDEN_CH; ic++)
                acc += out->W[oc * HIDDEN_CH + ic] * cur[ic * T + t];
            net->output[oc * T + t] = acc;
        }
    }
}

/* ================================================================
 * 反向传播
 * ================================================================ */
void tcn_backward(TCN *net, const float *d_output)
{
    int T = FRAME_LEN;

    /* ==== 清零所有梯�?==== */
    for (int l = 0; l < NUM_LAYERS; l++) {
        TCNBlock *blk = &net->blocks[l];
        fill_zeros(blk->dW, blk->out_ch * blk->in_ch * KERNEL_SIZE);
        fill_zeros(blk->db, blk->out_ch);
        if (blk->dW_res) {
            fill_zeros(blk->dW_res, blk->out_ch * blk->in_ch);
            fill_zeros(blk->db_res, blk->out_ch);
        }
        fill_zeros(blk->d_input, blk->in_ch * T);
    }
    OutLayer *out = &net->out;
    fill_zeros(out->dW, OUTPUT_CH * HIDDEN_CH);
    fill_zeros(out->db, OUTPUT_CH);
    fill_zeros(out->d_input, HIDDEN_CH * T);

    /* ==== 输出线性层反向 ==== */
    /* d_output [OUTPUT_CH * T] */
    for (int oc = 0; oc < OUTPUT_CH; oc++) {
        for (int t = 0; t < T; t++) {
            float g = d_output[oc * T + t];
            out->db[oc] += g;
            /* 取最后一�?block 的输出作为线性层输入 */
            const float *last_hidden = net->blocks[NUM_LAYERS - 1].output;
            for (int ic = 0; ic < HIDDEN_CH; ic++) {
                out->dW[oc * HIDDEN_CH + ic] += g * last_hidden[ic * T + t];
                out->d_input[ic * T + t]     += g * out->W[oc * HIDDEN_CH + ic];
            }
        }
    }

    /* ==== 逐层反向 ==== */
    const float *d_cur = out->d_input;
    for (int l = NUM_LAYERS - 1; l >= 0; l--) {
        block_backward(&net->blocks[l], d_cur);
        d_cur = net->blocks[l].d_input;
    }
}

/* ================================================================
 * 参数更新
 * ================================================================ */
void tcn_update(TCN *net, Optimizer **gsds)
{
    int idx = 0;
    for (int l = 0; l < NUM_LAYERS; l++) {
        TCNBlock *blk = &net->blocks[l];
        int Wsize = blk->out_ch * blk->in_ch * KERNEL_SIZE;
        gsd_step(gsds[idx++], blk->W, blk->dW);
        gsd_step(gsds[idx++], blk->b, blk->db);
        if (blk->W_res) {
            gsd_step(gsds[idx++], blk->W_res, blk->dW_res);
            gsd_step(gsds[idx++], blk->b_res, blk->db_res);
        } else {
            idx += 2; /* 占位，跳过（无投影层时空槽仍保留索引�?*/
        }
        (void)Wsize;
    }
    OutLayer *out = &net->out;
    gsd_step(gsds[idx++], out->W, out->dW);
    gsd_step(gsds[idx++], out->b, out->db);
}

/* ================================================================
 * 优化器管�?
 * 每个 block 分配 4 �?GSD 槽（W, b, W_res, b_res），
 * 其中 W_res/b_res 槽若无投影仍分配但不使用（n=0�?
 * ================================================================ */
Optimizer **tcn_create_optimizers(TCN *net, float lr, float momentum)
{
    int total = NUM_LAYERS * 4 + 2;
    Optimizer **gsds = (Optimizer **)malloc((size_t)total * sizeof(Optimizer *));
    if (!gsds) { fprintf(stderr, "[tcn] OOM opts\n"); exit(EXIT_FAILURE); }

    int idx = 0;
    for (int l = 0; l < NUM_LAYERS; l++) {
        TCNBlock *blk = &net->blocks[l];
        int Wsize = blk->out_ch * blk->in_ch * KERNEL_SIZE;
        gsds[idx++] = gsd_create(Wsize, lr, momentum);
        gsds[idx++] = gsd_create(blk->out_ch, lr, momentum);
        if (blk->W_res) {
            gsds[idx++] = gsd_create(blk->out_ch * blk->in_ch, lr, momentum);
            gsds[idx++] = gsd_create(blk->out_ch, lr, momentum);
        } else {
            gsds[idx++] = gsd_create(1, lr, momentum); /* 哑槽 */
            gsds[idx++] = gsd_create(1, lr, momentum);
        }
    }
    gsds[idx++] = gsd_create(OUTPUT_CH * HIDDEN_CH, lr, momentum);
    gsds[idx++] = gsd_create(OUTPUT_CH, lr, momentum);
    return gsds;
}

void tcn_free_optimizers(Optimizer **gsds)
{
    if (!gsds) return;
    int total = NUM_LAYERS * 4 + 2;
    for (int i = 0; i < total; i++)
        gsd_free(gsds[i]);
    free(gsds);
}
