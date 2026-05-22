/* gsd.h – 优化器：SGD（带动量）和 Adam
 *
 * 通过宏切换：
 *   #define USE_ADAM   1   → 使用 Adam
 *   #define USE_ADAM   0   → 使用 SGD + momentum
 *
 * SGD 更新规则：
 *   v[i] = momentum * v[i] + grad[i]
 *   param[i] -= lr * v[i]
 *
 * Adam 更新规则：
 *   m[i] = beta1*m[i] + (1-beta1)*grad[i]
 *   v[i] = beta2*v[i] + (1-beta2)*grad[i]^2
 *   m_hat = m[i] / (1 - beta1^t)
 *   v_hat = v[i] / (1 - beta2^t)
 *   param[i] -= lr * m_hat / (sqrt(v_hat) + eps)
 */
#ifndef GSD_H
#define GSD_H

#include <stdlib.h>

/* ===== 切换宏 =====
 * 0 → SGD + momentum
 * 1 → Adam
 */
#ifndef USE_ADAM
#define USE_ADAM 1
#endif

/* ---- SGD 结构体 ---- */
typedef struct {
    float  lr;
    float  momentum;
    float *velocity;
    int    n;
} GSD;

/* ---- Adam 结构体 ---- */
typedef struct {
    float  lr;
    float  beta1;   /* 一阶矩居量衰减系数，默认 0.9 */
    float  beta2;   /* 二阶矩居量衰减系数，默认 0.999 */
    float  eps;     /* 数字稳定项，默认 1e-8 */
    float *m;       /* 一阶矩 [n] */
    float *v;       /* 二阶矩 [n] */
    long   t;       /* 时间步计数器 */
    int    n;
} AdamOpt;

/* ================================================================
 * 统一接口：根据 USE_ADAM 自动选择对应类型和函数
 * ================================================================ */
#if USE_ADAM

  typedef AdamOpt Optimizer;

  /* 创建 Adam实例（beta1=0.9, beta2=0.999, eps=1e-8）*/
  Optimizer *gsd_create(int n, float lr, float momentum);
  void       gsd_step(Optimizer *opt, float *params, const float *grads);
  void       gsd_free(Optimizer *opt);

#else /* SGD */

  typedef GSD Optimizer;

  Optimizer *gsd_create(int n, float lr, float momentum);
  void       gsd_step(Optimizer *opt, float *params, const float *grads);
  void       gsd_free(Optimizer *opt);

#endif /* USE_ADAM */

#endif /* GSD_H */
