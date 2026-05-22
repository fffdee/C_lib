#include "hal/hal_memory.h"
#include "hal/hal_platform_memory.h"

#ifdef HAL_USE_STATIC_MEM

static unsigned char hal_heap[HAL_STATIC_HEAP_SIZE];
static size_t hal_heap_offset = 0;
static size_t hal_heap_max_used = 0;

void *hal_malloc(size_t size) {
    if (size == 0) return NULL;
    size = (size + 3) & ~3;
    if (hal_heap_offset + size > HAL_STATIC_HEAP_SIZE) return NULL;
    void *ptr = &hal_heap[hal_heap_offset];
    hal_heap_offset += size;
    if (hal_heap_offset > hal_heap_max_used) {
        hal_heap_max_used = hal_heap_offset;
    }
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

size_t hal_get_heap_used(void) {
    return hal_heap_offset;
}

size_t hal_get_heap_max_used(void) {
    return hal_heap_max_used;
}

size_t hal_get_heap_size(void) {
    return HAL_STATIC_HEAP_SIZE;
}

void hal_heap_reset(void) {
    hal_heap_offset = 0;
}

#else

void *hal_malloc(size_t size) {
    return platform_malloc(size);
}

void hal_free(void *ptr) {
    platform_free(ptr);
}

void *hal_calloc(size_t count, size_t size) {
    return platform_calloc(count, size);
}

void *hal_realloc(void *ptr, size_t size) {
    return platform_realloc(ptr, size);
}

#endif
