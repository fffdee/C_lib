#ifndef HAL_PLATFORM_MEMORY_H
#define HAL_PLATFORM_MEMORY_H

#include <stddef.h>

void *platform_malloc(size_t size);
void platform_free(void *ptr);
void *platform_calloc(size_t count, size_t size);
void *platform_realloc(void *ptr, size_t size);

#endif
