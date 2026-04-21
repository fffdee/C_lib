#ifndef HAL_MEMORY_H
#define HAL_MEMORY_H

#include <stddef.h>

#ifndef HAL_STATIC_HEAP_SIZE
#define HAL_STATIC_HEAP_SIZE (130 * 1024)
#endif

#ifdef HAL_USE_STATIC_MEM

void *hal_malloc(size_t size);
void hal_free(void *ptr);
void *hal_calloc(size_t count, size_t size);
void *hal_realloc(void *ptr, size_t size);

#else

#include <stdlib.h>

#define hal_malloc  malloc
#define hal_free    free
#define hal_calloc  calloc
#define hal_realloc realloc

#endif

#endif
