#include "hal/hal_memory.h"

#define malloc  hal_malloc
#define free    hal_free
#define calloc  hal_calloc
#define realloc hal_realloc

#define MINIMP3_IMPLEMENTATION
#define MINIMP3_NO_STDIO
#include "minimp3/minimp3.h"
#include "minimp3/minimp3_ex.h"
