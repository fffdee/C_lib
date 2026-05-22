/* utils.h – 基础工具：内存分配、随机初始化 */
#ifndef UTILS_H
#define UTILS_H

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

/* 分配 n 个 float，清零；失败则退出程序 */
float *alloc_float(int n);

/* 生成 [lo, hi] 之间的均匀随机 float */
float rand_float(float lo, float hi);

/* 将数组 a 的前 n 个元素填为 0 */
void fill_zeros(float *a, int n);

/* 用 Xavier 均匀初始化：[-scale, scale] */
void fill_random(float *a, int n, float scale);

/* 打印一维数组（调试用）*/
void print_array(const char *name, const float *a, int n);

#endif /* UTILS_H */
