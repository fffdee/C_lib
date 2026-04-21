#include "hal/hal_file.h"

struct hal_file {
    int dummy;
};

hal_file_t *hal_file_open(const char *path, int mode) { return NULL; }
int hal_file_write(const void *ptr, size_t size, size_t count, hal_file_t *file) { return 0; }
int hal_file_seek(hal_file_t *file, long offset, int origin) { return -1; }
long hal_file_tell(hal_file_t *file) { return -1; }
int hal_file_eof(hal_file_t *file) { return 1; }
void hal_file_close(hal_file_t *file) {}
