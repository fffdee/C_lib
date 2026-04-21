#include "hal/hal_memory.h"

#ifdef HAL_USE_STATIC_MEM

static unsigned char hal_heap[HAL_STATIC_HEAP_SIZE];
static size_t hal_heap_offset = 0;

void *hal_malloc(size_t size) {
    size = (size + 3) & ~3;
    if (hal_heap_offset + size > HAL_STATIC_HEAP_SIZE) return NULL;
    void *ptr = &hal_heap[hal_heap_offset];
    hal_heap_offset += size;
    return ptr;
}

void hal_free(void *ptr) {
    (void)ptr;
}

void *hal_calloc(size_t count, size_t size) {
    size_t total = count * size;
    void *ptr = hal_malloc(total);
    if (ptr) {
        unsigned char *p = (unsigned char *)ptr;
        for (size_t i = 0; i < total; i++) p[i] = 0;
    }
    return ptr;
}

void *hal_realloc(void *ptr, size_t size) {
    (void)ptr;
    return hal_malloc(size);
}

#endif
