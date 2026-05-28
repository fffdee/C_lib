#ifndef BNN_LOG_H
#define BNN_LOG_H

#include <stdio.h>

#ifndef BNN_LOG_LEVEL
#define BNN_LOG_LEVEL 2   /* 0:none 1:err 2:info 3:debug */
#endif

#if BNN_LOG_LEVEL >= 1
#define BNN_LOGE(fmt, ...) fprintf(stderr, "[BNN-E] " fmt "\n", ##__VA_ARGS__)
#else
#define BNN_LOGE(fmt, ...) ((void)0)
#endif

#if BNN_LOG_LEVEL >= 2
#define BNN_LOGI(fmt, ...) fprintf(stdout, "[BNN-I] " fmt "\n", ##__VA_ARGS__)
#else
#define BNN_LOGI(fmt, ...) ((void)0)
#endif

#if BNN_LOG_LEVEL >= 3
#define BNN_LOGD(fmt, ...) fprintf(stdout, "[BNN-D] " fmt "\n", ##__VA_ARGS__)
#else
#define BNN_LOGD(fmt, ...) ((void)0)
#endif

#define BNN_CHECK(cond, msg) do { if(!(cond)){ BNN_LOGE("CHECK failed: %s | %s", #cond, msg); } } while(0)
#define BNN_CHECK_RET(cond, ret) do { if(!(cond)){ BNN_LOGE("CHECK failed: %s", #cond); return (ret); } } while(0)

#endif
