#ifndef HAL_MEMORY_H
#define HAL_MEMORY_H

#include <stddef.h>

#ifndef HAL_STATIC_HEAP_SIZE
#define HAL_STATIC_HEAP_SIZE (150 * 1024)
#endif

#ifdef HAL_USE_STATIC_MEM

void *hal_malloc(size_t size);
void hal_free(void *ptr);
void *hal_calloc(size_t count, size_t size);
void *hal_realloc(void *ptr, size_t size);

size_t hal_get_heap_used(void);
size_t hal_get_heap_max_used(void);
size_t hal_get_heap_size(void);
void hal_heap_reset(void);

#else

#include <stdlib.h>

#define hal_malloc  malloc
#define hal_free    free
#define hal_calloc  calloc
#define hal_realloc realloc

static inline size_t hal_get_heap_used(void) { return 0; }
static inline size_t hal_get_heap_max_used(void) { return 0; }
static inline size_t hal_get_heap_size(void) { return 0; }
static inline void hal_heap_reset(void) { }

#endif

#endif
