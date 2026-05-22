# MP3 Codec API 文档

## 目录

- [概述](#概述)
- [编译配置](#编译配置)
- [平台宏定义](#平台宏定义)
- [内存使用分析](#内存使用分析)
- [数据结构](#数据结构)
- [错误码](#错误码)
- [编码器接口](#编码器接口)
  - [流式编码](#流式编码)
  - [整文件编码](#整文件编码)
- [解码器接口](#解码器接口)
  - [流式解码](#流式解码)
  - [整文件解码](#整文件解码)
- [使用示例](#使用示例)

---

## 概述

`mp3_codec.h` 提供了一套统一的 MP3 编解码接口，封装了 shine 编码器和 minimp3 解码器的底层实现。支持两种使用模式：

1. **流式处理**：逐帧处理，适合内存受限的 MCU 平台
2. **整文件处理**：一次性完成编码/解码，适合 Linux 等平台

所有接口都通过 HAL 层实现平台无关的内存和 IO 操作。

---

## 编译配置

使用 CMake 构建项目时，库文件为 `libmp3codec.a`，只需包含头文件：

```c
#include "mp3_codec.h"
```

链接时添加 `mp3codec` 库（自动包含依赖）：
```cmake
target_link_libraries(your_target PRIVATE mp3codec)
```

内存模式通过 CMake 选项控制：

| CMake 选项 | 说明 | 示例 |
|-----------|------|------|
| `-DHAL_USE_STATIC_MEM=ON` | 启用静态内存池 | `cmake -DHAL_USE_STATIC_MEM=ON ..` |
| `-DHAL_USE_STATIC_MEM=OFF` | 使用系统 malloc/free（默认） | `cmake -DHAL_USE_STATIC_MEM=OFF ..` |
| `-DHAL_STATIC_HEAP_SIZE=262144` | 设置静态堆大小（字节） | `cmake -DHAL_STATIC_HEAP_SIZE=262144 ..` |

使用脚本快速构建：
```bash
# 动态内存（默认）
bash build_linux.sh

# 静态内存
bash build_linux.sh STATIC=ON

# 静态内存 + 自定义堆大小
bash build_linux.sh STATIC=ON HEAP=524288
```

在代码中可通过以下函数查看内存使用情况（静态模式下有效）：

```c
#include "hal/hal_memory.h"

size_t used = hal_get_heap_used();       // 当前已用字节数
size_t max  = hal_get_heap_max_used();   // 历史最大使用字节数
size_t total = hal_get_heap_size();      // 堆总大小

hal_heap_reset();                        // 重置堆（谨慎使用）
```

---

## 平台宏定义

通过 CMake 的 `PLATFORM` 选项设置目标平台：

| CMake 选项 | 定义的宏 | 说明 |
|-----------|---------|------|
| `-DPLATFORM=linux` | `HAL_PLATFORM_LINUX` | Linux 平台 |
| `-DPLATFORM=mcu` | `HAL_PLATFORM_MCU` | MCU 平台 |

在代码中可通过以下宏判断平台：

```c
#include "hal/hal_system.h"

#if HAL_IS_LINUX
    // Linux 平台特定代码
#elif HAL_IS_MCU
    // MCU 平台特定代码
#endif
```

| 宏 | 值 | 说明 |
|-----|------|------|
| `HAL_IS_LINUX` | 1 或 0 | 是否为 Linux 平台 |
| `HAL_IS_MCU` | 1 或 0 | 是否为 MCU 平台 |

---

## 内存使用分析

### 流式（逐帧）处理模式

适合 MCU 等内存受限平台，最小内存需求约 **130 KB**。

#### 编码器内存占用

| 组件 | 大小（字节） | 说明 |
|-----|------------|------|
| `shine_t` | ~128KB | shine 编码器内部状态 |
| `mp3_encoder_t` | ~4.6KB | 包含 PCM 缓冲区（2×1152×2） |
| 总计 | ~132.6KB | |

#### 解码器内存占用

| 组件 | 大小（字节） | 说明 |
|-----|------------|------|
| `mp3dec_t` | ~4KB | minimp3 解码器内部状态 |
| PCM 缓冲区 | ~4.6KB | `MINIMP3_MAX_SAMPLES_PER_FRAME` |
| `mp3_decoder_t` | ~4KB | 解码器结构体 |
| 总计 | ~12.6KB | |

**同时运行编码和解码的总内存需求：约 145 KB**

---

### 整文件处理模式

内存占用取决于文件大小，适合 Linux 平台：

- 编码器：需要读取整个 WAV 的 PCM 数据
- 解码器：需要读取整个 MP3 文件 + 输出 PCM 缓冲区

---

## 推荐配置

| 平台 | 内存模式 | `HAL_STATIC_HEAP_SIZE` |
|-----|---------|-----------------------|
| Linux | 动态（默认） | 无需设置 |
| MCU（仅编码） | 静态 | 135 KB (138240) |
| MCU（仅解码） | 静态 | 16 KB (16384) |
| MCU（编码+解码） | 静态 | 150 KB (153600) |

---

## 数据结构

### `mp3_encoder_config_t`

编码器配置结构体

| 字段 | 类型 | 说明 |
|-----|------|------|
| `sample_rate` | `int` | 输入采样率（Hz），0 表示从 WAV 头读取 |
| `channels` | `int` | 输入声道数，0 表示从 WAV 头读取 |
| `bitrate` | `int` | 输出比特率（kbps），推荐值：128 |

示例：
```c
mp3_encoder_config_t config = {
    .sample_rate = 44100,
    .channels = 2,
    .bitrate = 128
};
```

### `mp3_decoder_info_t`

解码器信息结构体

| 字段 | 类型 | 说明 |
|-----|------|------|
| `sample_rate` | `int` | 输出采样率（Hz） |
| `channels` | `int` | 输出声道数 |
| `layer` | `int` | MP3 层类型（通常 3） |
| `avg_bitrate_kbps` | `int` | 平均比特率（kbps） |
| `samples` | `size_t` | 总样本数（交错，包含所有声道） |

示例：
```c
mp3_decoder_info_t info;
mp3_decode_file("input.mp3", "output.wav", &info);
printf("采样率: %d Hz, 声道: %d\n", info.sample_rate, info.channels);
```

### `mp3_encode_output_cb`

编码输出回调类型

```c
typedef void (*mp3_encode_output_cb)(const uint8_t *data, size_t size, void *user_data);
```

| 参数 | 类型 | 说明 |
|-----|------|------|
| `data` | `const uint8_t *` | MP3 数据指针 |
| `size` | `size_t` | 数据大小（字节） |
| `user_data` | `void *` | 用户自定义上下文 |

示例：
```c
void my_output_cb(const uint8_t *data, size_t size, void *user_data) {
    hal_file_t *fp = (hal_file_t *)user_data;
    hal_file_write(data, 1, size, fp);
}
```

### `mp3_decode_output_cb`

解码输出回调类型

```c
typedef void (*mp3_decode_output_cb)(const int16_t *pcm, size_t frames, const mp3_decoder_info_t *info, void *user_data);
```

| 参数 | 类型 | 说明 |
|-----|------|------|
| `pcm` | `const int16_t *` | PCM 数据指针（交错格式） |
| `frames` | `size_t` | 帧数（每个 frame 包含 `info->channels` 个样本） |
| `info` | `const mp3_decoder_info_t *` | 当前帧的格式信息 |
| `user_data` | `void *` | 用户自定义上下文 |

示例：
```c
void my_pcm_cb(const int16_t *pcm, size_t frames, const mp3_decoder_info_t *info, void *user_data) {
    hal_audio_write((hal_audio_t *)user_data, pcm, frames);
}
```

---

## 错误码

| 宏定义 | 值 | 含义 |
|-------|---|------|
| `MP3_CODEC_OK` | 0 | 成功 |
| `MP3_CODEC_ERR_PARAM` | -1 | 参数无效 |
| `MP3_CODEC_ERR_MEMORY` | -2 | 内存不足 |
| `MP3_CODEC_ERR_IO` | -3 | 文件 IO 错误 |
| `MP3_CODEC_ERR_FORMAT` | -4 | 格式不支持 |
| `MP3_CODEC_ERR_ENCODE` | -5 | 编码失败 |
| `MP3_CODEC_ERR_DECODE` | -6 | 解码失败 |

---

## 编码器接口

### 流式编码

逐帧处理 PCM 数据，适合内存受限平台。

#### `mp3_encoder_create`

创建编码器实例

```c
mp3_encoder_t *mp3_encoder_create(const mp3_encoder_config_t *config);
```

| 参数 | 类型 | 说明 |
|-----|------|------|
| `config` | `const mp3_encoder_config_t *` | 编码配置（必填） |

**返回值**：编码器指针，失败返回 `NULL`

---

#### `mp3_encoder_encode_interleaved`

编码 PCM 数据（交错格式）

```c
int mp3_encoder_encode_interleaved(mp3_encoder_t *enc, const int16_t *pcm, int frames, mp3_encode_output_cb output_cb, void *user_data);
```

| 参数 | 类型 | 说明 |
|-----|------|------|
| `enc` | `mp3_encoder_t *` | 编码器实例 |
| `pcm` | `const int16_t *` | PCM 数据（交错，左/右/左/右...） |
| `frames` | `int` | 帧数（每帧 = 声道数 × 样本数） |
| `output_cb` | `mp3_encode_output_cb` | 输出回调（必填） |
| `user_data` | `void *` | 用户上下文 |

**返回值**：错误码，成功返回 `MP3_CODEC_OK`

---

#### `mp3_encoder_flush`

刷新编码器内部缓冲区（编码结束时必须调用）

```c
int mp3_encoder_flush(mp3_encoder_t *enc, mp3_encode_output_cb output_cb, void *user_data);
```

| 参数 | 类型 | 说明 |
|-----|------|------|
| `enc` | `mp3_encoder_t *` | 编码器实例 |
| `output_cb` | `mp3_encode_output_cb` | 输出回调（必填） |
| `user_data` | `void *` | 用户上下文 |

**返回值**：错误码，成功返回 `MP3_CODEC_OK`

---

#### `mp3_encoder_get_samples_per_frame`

获取每帧需要的样本数

```c
int mp3_encoder_get_samples_per_frame(const mp3_encoder_t *enc);
```

| 参数 | 类型 | 说明 |
|-----|------|------|
| `enc` | `const mp3_encoder_t *` | 编码器实例 |

**返回值**：每帧样本数，失败返回 -1

---

#### `mp3_encoder_destroy`

销毁编码器实例，释放资源

```c
void mp3_encoder_destroy(mp3_encoder_t *enc);
```

| 参数 | 类型 | 说明 |
|-----|------|------|
| `enc` | `mp3_encoder_t *` | 编码器实例（NULL 安全） |

---

### 整文件编码

一次性完成 WAV 到 MP3 的转换。

#### `mp3_encode_file`

编码 WAV 文件为 MP3 文件

```c
int mp3_encode_file(const char *wav_path, const char *mp3_path, const mp3_encoder_config_t *config);
```

| 参数 | 类型 | 说明 |
|-----|------|------|
| `wav_path` | `const char *` | 输入 WAV 文件路径 |
| `mp3_path` | `const char *` | 输出 MP3 文件路径 |
| `config` | `const mp3_encoder_config_t *` | 配置（可选，为 NULL 时从 WAV 头读取参数） |

**返回值**：错误码，成功返回 `MP3_CODEC_OK`

**注意**：
- 仅支持 16-bit PCM WAV 格式
- 如果 `config.sample_rate` 或 `config.channels` 为 0，自动从 WAV 头读取

---

## 解码器接口

### 流式解码

逐帧处理 MP3 数据，边解码边输出 PCM。

#### `mp3_decoder_create`

创建解码器实例

```c
mp3_decoder_t *mp3_decoder_create(void);
```

**返回值**：解码器指针，失败返回 `NULL`

---

#### `mp3_decoder_decode_frame`

解码一帧 MP3 数据

```c
int mp3_decoder_decode_frame(mp3_decoder_t *dec, const uint8_t *mp3_data, size_t mp3_size, int *bytes_consumed, mp3_decode_output_cb output_cb, void *user_data);
```

| 参数 | 类型 | 说明 |
|-----|------|------|
| `dec` | `mp3_decoder_t *` | 解码器实例 |
| `mp3_data` | `const uint8_t *` | MP3 数据指针 |
| `mp3_size` | `size_t` | MP3 数据大小（字节） |
| `bytes_consumed` | `int *` | [输出] 本帧消耗的字节数（可选，可为 NULL） |
| `output_cb` | `mp3_decode_output_cb` | PCM 输出回调（必填） |
| `user_data` | `void *` | 用户上下文 |

**返回值**：错误码，成功返回 `MP3_CODEC_OK`

---

#### `mp3_decoder_reset`

重置解码器状态（用于重新开始解码）

```c
void mp3_decoder_reset(mp3_decoder_t *dec);
```

| 参数 | 类型 | 说明 |
|-----|------|------|
| `dec` | `mp3_decoder_t *` | 解码器实例（NULL 安全） |

---

#### `mp3_decoder_destroy`

销毁解码器实例，释放资源

```c
void mp3_decoder_destroy(mp3_decoder_t *dec);
```

| 参数 | 类型 | 说明 |
|-----|------|------|
| `dec` | `mp3_decoder_t *` | 解码器实例（NULL 安全） |

---

### 整文件解码

一次性完成 MP3 到 WAV 的转换。

#### `mp3_decode_file`

解码 MP3 文件为 WAV 文件

```c
int mp3_decode_file(const char *mp3_path, const char *wav_path, mp3_decoder_info_t *info);
```

| 参数 | 类型 | 说明 |
|-----|------|------|
| `mp3_path` | `const char *` | 输入 MP3 文件路径 |
| `wav_path` | `const char *` | 输出 WAV 文件路径 |
| `info` | `mp3_decoder_info_t *` | [输出] 解码信息（可选，可为 NULL） |

**返回值**：错误码，成功返回 `MP3_CODEC_OK`

---

## 使用示例

### 示例 1：整文件编解码（最简单）

```c
#include "mp3_codec.h"

int main(void) {
    // 编码：WAV → MP3
    mp3_encoder_config_t enc_cfg = {
        .bitrate = 128
    };
    int ret = mp3_encode_file("test.wav", "output.mp3", &enc_cfg);
    if (ret != MP3_CODEC_OK) {
        return -1;
    }

    // 解码：MP3 → WAV
    mp3_decoder_info_t dec_info;
    ret = mp3_decode_file("output.mp3", "output.wav", &dec_info);
    if (ret != MP3_CODEC_OK) {
        return -1;
    }

    printf("完成！解码结果: %d Hz, %d 声道\n", dec_info.sample_rate, dec_info.channels);
    return 0;
}
```

---

### 示例 2：流式编码（逐帧处理）

```c
#include "mp3_codec.h"
#include "hal/hal_file.h"

void encode_output_cb(const uint8_t *data, size_t size, void *user_data) {
    hal_file_t *fp = (hal_file_t *)user_data;
    hal_file_write(data, 1, size, fp);
}

int main(void) {
    mp3_encoder_config_t cfg = {
        .sample_rate = 44100,
        .channels = 2,
        .bitrate = 128
    };

    mp3_encoder_t *enc = mp3_encoder_create(&cfg);
    if (!enc) return -1;

    hal_file_t *fp = hal_file_open("output.mp3", HAL_FILE_WRITE);

    int samples_per_frame = mp3_encoder_get_samples_per_frame(enc);
    int16_t pcm[samples_per_frame * cfg.channels];

    while (/* 从源读取 PCM 数据 */) {
        int frames_read = /* 实际读取帧数 */;
        mp3_encoder_encode_interleaved(enc, pcm, frames_read, encode_output_cb, fp);
    }

    mp3_encoder_flush(enc, encode_output_cb, fp);
    mp3_encoder_destroy(enc);
    hal_file_close(fp);

    return 0;
}
```

---

### 示例 3：流式解码（逐帧播放）

```c
#include "mp3_codec.h"
#include "hal/hal_audio.h"
#include "hal/hal_file.h"

void decode_pcm_cb(const int16_t *pcm, size_t frames, const mp3_decoder_info_t *info, void *user_data) {
    hal_audio_write((hal_audio_t *)user_data, pcm, frames);
}

int main(void) {
    mp3_decoder_t *dec = mp3_decoder_create();
    if (!dec) return -1;

    hal_file_t *fp = hal_file_open("input.mp3", HAL_FILE_READ);
    hal_file_seek(fp, 0, HAL_SEEK_END);
    size_t size = (size_t)hal_file_tell(fp);
    hal_file_seek(fp, 0, HAL_SEEK_SET);

    uint8_t *mp3_data = (uint8_t *)hal_malloc(size);
    hal_file_read(mp3_data, 1, size, fp);
    hal_file_close(fp);

    hal_audio_t *audio = hal_audio_open(44100, 2, 16);

    size_t offset = 0;
    while (offset < size) {
        int consumed = 0;
        int ret = mp3_decoder_decode_frame(dec, mp3_data + offset, size - offset, &consumed, decode_pcm_cb, audio);
        if (ret != MP3_CODEC_OK) break;
        if (consumed <= 0) break;
        offset += (size_t)consumed;
    }

    mp3_decoder_destroy(dec);
    hal_audio_close(audio);
    hal_free(mp3_data);

    return 0;
}
```

---

## 线程安全

接口**不是**线程安全的。如果在多线程环境使用，需自行加锁保护。

---

## 平台相关

- **Linux**：使用标准 IO 和系统内存（malloc/free），ALSA 可选
- **MCU**：需实现 HAL 层的存根，提供 `hal_file_*`、`hal_audio_*` 和内存接口实现

### MCU 平台内存接口

MCU 平台在 **非静态模式**（`HAL_USE_STATIC_MEM=OFF`）下，需要用户提供平台内存接口：

| 文件 | 说明 |
|------|------|
| `hal/src/mcu/hal_platform_memory_mcu.c` | 平台内存桩实现（已提供） |
| `hal/include/hal/hal_platform_memory.h` | 平台内存接口头文件 |

平台内存接口定义（`hal_platform_memory.h`）：

```c
void *platform_malloc(size_t size);
void platform_free(void *ptr);
void *platform_calloc(size_t count, size_t size);
void *platform_realloc(void *ptr, size_t size);
```

**接入方式**：在 MCU 项目中创建 `platform_memory.c`，实现上述 4 个函数：

```c
// platform_memory.c
#include "hal/hal_platform_memory.h"

void *platform_malloc(size_t size) {
    return your_malloc(size);  // 调用 MCU 的堆管理器
}

void platform_free(void *ptr) {
    your_free(ptr);
}

void *platform_calloc(size_t count, size_t size) {
    void *ptr = platform_malloc(count * size);
    if (ptr) {
        memset(ptr, 0, count * size);
    }
    return ptr;
}

void *platform_realloc(void *ptr, size_t size) {
    void *new_ptr = platform_malloc(size);
    if (new_ptr && ptr) {
        memcpy(new_ptr, ptr, size);
        platform_free(ptr);
    }
    return new_ptr;
}
```

然后在 CMakeLists.txt 中替换源文件：

```cmake
# 替换为你的实现
${CMAKE_SOURCE_DIR}/hal/src/mcu/hal_platform_memory_mcu.c
→
your_platform_path/platform_memory.c
```

如果在 MCU 平台使用静态内存模式（`HAL_USE_STATIC_MEM=ON`），则**无需实现**平台内存函数，HAL 层使用内置的静态内存池。

---

## 版本兼容性

| 版本 | 说明 |
|-----|------|
| 1.0.0 | 初始版本，提供流式和整文件接口 |
