/* gsd.c */
#include "gsd.h"
#include "utils.h"
#include <math.h>

/* ================================================================
 * SGD + momentum
 * ================================================================ */
#if !USE_ADAM

Optimizer *gsd_create(int n, float lr, float momentum) {
    GSD *g      = (GSD *)malloc(sizeof(GSD));
    if (!g) { fprintf(stderr, "[gsd] OOM\n"); exit(EXIT_FAILURE); }
    g->n        = n;
    g->lr       = lr;
    g->momentum = momentum;
    g->velocity = alloc_float(n);
    return g;
}

void gsd_step(Optimizer *gsd, float *params, const float *grads) {
    for (int i = 0; i < gsd->n; i++) {
        gsd->velocity[i] = gsd->momentum * gsd->velocity[i] + grads[i];
        params[i]       -= gsd->lr * gsd->velocity[i];
    }
}

void gsd_free(Optimizer *gsd) {
    if (gsd) { free(gsd->velocity); free(gsd); }
}

/* ================================================================
 * Adam
 * ================================================================ */
#else /* USE_ADAM */

Optimizer *gsd_create(int n, float lr, float momentum) {
    AdamOpt *a = (AdamOpt *)malloc(sizeof(AdamOpt));
    if (!a) { fprintf(stderr, "[adam] OOM\n"); exit(EXIT_FAILURE); }
    a->n     = n;
    a->lr    = lr;
    a->beta1 = (momentum > 0.0f) ? momentum : 0.9f; /* momentum 参数复用为 beta1 */
    a->beta2 = 0.999f;
    a->eps   = 1e-8f;
    a->t     = 0;
    a->m     = alloc_float(n);
    a->v     = alloc_float(n);
    return a;
}

void gsd_step(Optimizer *opt, float *params, const float *grads) {
    opt->t++;
    float b1t = 1.0f - powf(opt->beta1, (float)opt->t);
    float b2t = 1.0f - powf(opt->beta2, (float)opt->t);
    for (int i = 0; i < opt->n; i++) {
        opt->m[i] = opt->beta1 * opt->m[i] + (1.0f - opt->beta1) * grads[i];
        opt->v[i] = opt->beta2 * opt->v[i] + (1.0f - opt->beta2) * grads[i] * grads[i];
        float m_hat = opt->m[i] / b1t;
        float v_hat = opt->v[i] / b2t;
        params[i] -= opt->lr * m_hat / (sqrtf(v_hat) + opt->eps);
    }
}

void gsd_free(Optimizer *opt) {
    if (opt) { free(opt->m); free(opt->v); free(opt); }
}

#endif /* USE_ADAM */
