/* utils.c */
#include "utils.h"

float *alloc_float(int n) {
    float *p = (float *)calloc((size_t)n, sizeof(float));
    if (!p) {
        fprintf(stderr, "[utils] OOM: failed to alloc %d floats\n", n);
        exit(EXIT_FAILURE);
    }
    return p;
}

float rand_float(float lo, float hi) {
    return lo + (hi - lo) * ((float)rand() / (float)RAND_MAX);
}

void fill_zeros(float *a, int n) {
    memset(a, 0, (size_t)n * sizeof(float));
}

void fill_random(float *a, int n, float scale) {
    for (int i = 0; i < n; i++)
        a[i] = rand_float(-scale, scale);
}

void print_array(const char *name, const float *a, int n) {
    printf("%s: [", name);
    for (int i = 0; i < n; i++)
        printf("%.4f%s", a[i], i < n - 1 ? ", " : "]\n");
}
