/* tcn.h \u2013 TCN \u7f51\u7edc\u7ed3\u6784\u4f53\u5b9a\u4e49
 *
 * \u67b6\u6784\u6982\u89c8
 * -----------------
 *  \u8f93\u5165\u5e27\u957f : FRAME_LEN = 48
 *  4 \u4e2a TCN \u6b8b\u5dee\u5757\uff0cK=3\uff0c dilation = 1,2,4,8
 *  \u901a\u9053\u6570  : \u7b2c 1 \u5c42 INPUT_CH->HIDDEN_CH\uff0c\u540e\u7eed\u5c42 HIDDEN_CH->HIDDEN_CH
 *  \u8f93\u51fa    : \u7ebf\u6027\u5c42 HIDDEN_CH -> OUTPUT_CH\uff0c\u9884\u6d4b\u4e0b\u4e00\u65f6\u523b\u7684\u503c
 *
 *  \u611f\u53d7\u91ce = 1 + \u03a3 (K-1)*d = 1 + 2*(1+2+4+8) = 31
 *
 * \u6570\u636e\u5e03\u5c40\uff08\u884c\u4e3b\u5e8f\uff09
 * -----------------
 *  \u5f20\u91cf x[ch][T] \u5b58\u50a8\u4e3a x[ch * T + t]
 *  \u5377\u79ef\u6838 W[oc][ic][k] \u5b58\u50a8\u4e3a W[oc*(in_ch*K) + ic*K + k]
 */
#ifndef TCN_H
#define TCN_H

#include "gsd.h"

/* ===== \u8d85\u53c2\u6570 ===== */
#define FRAME_LEN    48    /* \u5e27\u957f */
#define KERNEL_SIZE  3     /* \u5377\u79ef\u6838\u5927\u5c0f K */
#define NUM_LAYERS   4     /* TCN \u6b8b\u5dee\u5757\u6570\u91cf */
#define INPUT_CH     1     /* \u8f93\u5165\u901a\u9053 */
#define HIDDEN_CH    8     /* \u9690\u85cf\u901a\u9053 */
#define OUTPUT_CH    1     /* \u8f93\u51fa\u901a\u9053 */

/* \u6bcf\u5c42\u7684\u6269\u5f20\u7cfb\u6570 */
extern const int TCN_DILATIONS[NUM_LAYERS]; /* {1,2,4,8} */

/* =====================================================
 * TCNBlock \u2013 \u4e00\u4e2a dilated causal conv \u6b8b\u5dee\u5757
 * ===================================================== */
typedef struct {
    int in_ch;     /* \u8f93\u5165\u901a\u9053\u6570 */
    int out_ch;    /* \u8f93\u51fa\u901a\u9053\u6570 */
    int dilation;  /* \u6269\u5f20\u7cfb\u6570 d */

    /* ------- \u4e3b\u5377\u79ef\u6743\u91cd ------- */
    /* W  : [out_ch][in_ch][K], \u5e73\u94fa: out_ch * in_ch * K \u4e2a float */
    float *W;
    float *b;      /* [out_ch] */

    /* ------- 1x1 \u6b8b\u5dee\u6295\u5f71\uff08\u4ec5\u5f53 in_ch != out_ch \u65f6\u4f7f\u7528\uff09 ------- */
    float *W_res;  /* [out_ch][in_ch], NULL if in_ch==out_ch */
    float *b_res;  /* [out_ch],        NULL if in_ch==out_ch */

    /* ------- \u6743\u91cd\u68af\u5ea6 ------- */
    float *dW;
    float *db;
    float *dW_res; /* NULL if in_ch==out_ch */
    float *db_res; /* NULL if in_ch==out_ch */

    /* ------- \u524d\u5411\u7f13\u5b58 ------- */
    /* pre_act : \u5377\u79ef\u540e\u3001ReLU \u524d\u7684\u4e2d\u95f4\u5c42 [out_ch * FRAME_LEN] */
    float *pre_act;
    /* output  : ReLU + \u6b8b\u5dee\u540e\u7684\u5757\u8f93\u51fa [out_ch * FRAME_LEN] */
    float *output;
    /* \u4e0d\u62e5\u6709\uff0c\u53ea\u662f\u6307\u9488\uff0c\u6307\u5411\u4e0a\u4e00\u5c42 output \u6216\u539f\u59cb\u8f93\u5165 */
    const float *input_cache;

    /* ------- \u8f93\u5165\u68af\u5ea6\uff08\u5411\u4e0b\u4f20\u9012\uff09 ------- */
    float *d_input; /* [in_ch * FRAME_LEN] */
} TCNBlock;

/* =====================================================
 * OutLayer \u2013 \u5c55\u5e73\u7ebf\u6027\u5c42 HIDDEN_CH -> OUTPUT_CH
 * ===================================================== */
typedef struct {
    float *W;   /* [OUTPUT_CH * HIDDEN_CH] */
    float *b;   /* [OUTPUT_CH] */
    float *dW;
    float *db;
    /* \u5c55\u5e73\u8f93\u5165\u68af\u5ea6\uff0c\u8f83\u5927\uff0c[HIDDEN_CH * FRAME_LEN] */
    float *d_input;
} OutLayer;

/* =====================================================
 * TCN \u2013 \u5b8c\u6574\u7f51\u7edc
 * ===================================================== */
typedef struct {
    TCNBlock blocks[NUM_LAYERS];
    OutLayer out;
    /* \u6700\u7ec8\u8f93\u51fa [OUTPUT_CH * FRAME_LEN] */
    float *output;
} TCN;

/* ---- API ---- */

/* \u521b\u5efa\u5e76\u968f\u673a\u521d\u59cb\u5316\u7f51\u7edc\u6743\u91cd */
TCN *tcn_create(void);

/* \u91ca\u653e\u5168\u90e8\u5185\u5b58 */
void tcn_free(TCN *net);

/* \u524d\u5411\u4f20\u64ad\uff1ainput[INPUT_CH * FRAME_LEN] -> net->output[OUTPUT_CH * FRAME_LEN] */
void tcn_forward(TCN *net, const float *input);

/* \u53cd\u5411\u4f20\u64ad\uff1ad_output[OUTPUT_CH * FRAME_LEN] -> \u586b\u5145\u5404\u5c42 dW/db/d_input */
void tcn_backward(TCN *net, const float *d_output);

/* \u7528 GSD \u4f18\u5316\u5668\u66f4\u65b0\u5168\u90e8\u6743\u91cd
 * gsds[0]     : block 0 \u7684 W
 * gsds[1]     : block 0 \u7684 b
 * gsds[2..5]  : block 1  ...
 * gsds[4*NUM_LAYERS]   : OutLayer W
 * gsds[4*NUM_LAYERS+1] : OutLayer b
 * \u5171 4*NUM_LAYERS+2 \u4e2a GSD \u5b9e\u4f8b
 */
void tcn_update(TCN *net, Optimizer **gsds);

/* \u521b\u5efa\u5bf9\u5e94\u7f51\u7edc\u7684\u6240\u6709 GSD \u5b9e\u4f8b\uff08\u5185\u90e8\u81ea\u52a8\u5206\u914d\uff09 */
Optimizer **tcn_create_optimizers(TCN *net, float lr, float momentum);

/* \u91ca\u653e\u6240\u6709 GSD \u5b9e\u4f8b */
void tcn_free_optimizers(Optimizer **gsds);

#endif /* TCN_H */
