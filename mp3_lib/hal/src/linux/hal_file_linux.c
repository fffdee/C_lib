#include "hal/hal_file.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct hal_file {
    FILE *fp;
};

static const char *mode_to_string(int mode) {
    switch (mode) {
    case HAL_FILE_READ:   return "rb";
    case HAL_FILE_WRITE:  return "wb";
    case HAL_FILE_APPEND: return "ab";
    default:              return "rb";
    }
}

hal_file_t *hal_file_open(const char *path, int mode) {
    FILE *fp = fopen(path, mode_to_string(mode));
    if (!fp) return NULL;
    hal_file_t *f = (hal_file_t *)malloc(sizeof(hal_file_t));
    if (!f) { fclose(fp); return NULL; }
    f->fp = fp;
    return f;
}

int hal_file_read(void *ptr, size_t size, size_t count, hal_file_t *file) {
    if (!file || !file->fp) return 0;
    return (int)fread(ptr, size, count, file->fp);
}

int hal_file_write(const void *ptr, size_t size, size_t count, hal_file_t *file) {
    if (!file || !file->fp) return 0;
    return (int)fwrite(ptr, size, count, file->fp);
}

int hal_file_seek(hal_file_t *file, long offset, int origin) {
    if (!file || !file->fp) return -1;
    int whence;
    switch (origin) {
    case HAL_SEEK_SET: whence = SEEK_SET; break;
    case HAL_SEEK_CUR: whence = SEEK_CUR; break;
    case HAL_SEEK_END: whence = SEEK_END; break;
    default: whence = SEEK_SET; break;
    }
    return fseek(file->fp, offset, whence);
}

long hal_file_tell(hal_file_t *file) {
    if (!file || !file->fp) return -1;
    return ftell(file->fp);
}

int hal_file_eof(hal_file_t *file) {
    if (!file || !file->fp) return 1;
    return feof(file->fp);
}

void hal_file_close(hal_file_t *file) {
    if (!file) return;
    if (file->fp) fclose(file->fp);
    free(file);
}
