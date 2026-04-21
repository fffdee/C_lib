#ifndef HAL_FILE_H
#define HAL_FILE_H

#include <stddef.h>

#define HAL_FILE_READ   0
#define HAL_FILE_WRITE  1
#define HAL_FILE_APPEND 2

#define HAL_SEEK_SET 0
#define HAL_SEEK_CUR 1
#define HAL_SEEK_END 2

typedef struct hal_file hal_file_t;

hal_file_t *hal_file_open(const char *path, int mode);
int hal_file_read(void *ptr, size_t size, size_t count, hal_file_t *file);
int hal_file_write(const void *ptr, size_t size, size_t count, hal_file_t *file);
int hal_file_seek(hal_file_t *file, long offset, int origin);
long hal_file_tell(hal_file_t *file);
int hal_file_eof(hal_file_t *file);
void hal_file_close(hal_file_t *file);

#endif
