# MP3 Encoder & Decoder Library

基于 shine (编码器) 和 minimp3 (解码器) 的MP3编解码库，提供跨平台的硬件抽象层 (HAL)，支持Linux和MCU平台。

## 目录结构

```
mp3_lib/
├── encoder/              # shine MP3编码器
│   ├── include/shine/
│   │   ├── layer3.h     # 公共编码接口
│   │   └── bitstream.h  # 比特流接口
│   └── src/             # 编码器实现源码
├── decoder/             # minimp3 MP3解码器
│   ├── include/minimp3/
│   │   ├── minimp3.h    # 核心解码API
│   │   └── minimp3_ex.h # 扩展解码API
│   └── src/
│       └── minimp3_impl.c
├── hal/                 # 硬件抽象层
│   ├── include/hal/
│   │   ├── hal_file.h   # 文件操作接口
│   │   ├── hal_audio.h  # 音频输出接口
│   │   ├── hal_memory.h # 内存管理接口
│   │   └── hal_system.h # 系统接口
│   └── src/
│       ├── linux/       # Linux平台实现
│       └── mcu/         # MCU平台存根
├── example/
│   └── mp3_demo.c       # 编解码验证示例
├── CMakeLists.txt       # 顶层构建配置
└── build_linux.sh       # Linux构建脚本
```

---

## 1. 编解码库使用方法

### 1.1 编译项目

**Linux平台：**
```bash
# 默认构建（动态内存）
bash build_linux.sh

# 静态内存构建（适用于MCU）
bash build_linux.sh STATIC=ON
bash build_linux.sh STATIC=ON HEAP=131072  # 指定堆大小为128KB
```

**CMake直接构建：**
```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . -j$(nproc)
```

**MCU平台：** 在目标MCU上使用对应工具链交叉编译。

### 1.2 运行验证程序

```bash
# 1. 准备一个WAV文件为 test.wav
# 2. 运行程序
./build/mp3_demo

# 输出文件：
#   output.mp3  - 编码后的MP3文件
#   output.wav  - 解码还原的WAV文件
```

---

## 2. 关键参数设置

### 2.1 Shine编码器参数

**头文件：** `encoder/include/shine/layer3.h`

#### 采样率 (Sample Rate)

| MPEG版本 | 支持采样率 |
|---------|-----------|
| MPEG-I  | 44100, 48000, 32000 Hz |
| MPEG-II | 22050, 24000, 16000 Hz |
| MPEG-2.5| 11025, 12000, 8000 Hz |

#### 比特率 (Bitrate)

| MPEG版本 | 支持比特率 (kbps) |
|---------|-----------------|
| MPEG-I  | 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320 |
| MPEG-II | 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160 |
| MPEG-2.5| 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160 |

#### 声道模式 (Channel Mode)

```c
enum modes {
    STEREO       = 0,  // 双声道立体声
    JOINT_STEREO = 1,  // 联合立体声（默认，推荐）
    DUAL_CHANNEL = 2,  // 双声道（两个独立单声道）
    MONO         = 3   // 单声道
};
```

#### 预加重 (Emphasis)

```c
enum emph {
    NONE    = 0,  // 无预加重（默认）
    MU50_15 = 1,  // 50/15微妙
    CITT    = 3   // CITT标准
};
```

#### 编码配置示例

```c
shine_config_t config;

// 设置MPEG默认值
shine_set_config_mpeg_defaults(&config.mpeg);

// 音频参数
config.wave.channels = PCM_STEREO;    // 或 PCM_MONO
config.wave.samplerate = 44100;        // 采样率

// MP3参数
config.mpeg.bitr = 128;                 // 比特率 (kbps)
config.mpeg.mode = JOINT_STEREO;        // 声道模式
config.mpeg.emph = NONE;                // 预加重
config.mpeg.copyright = 0;               // 版权标记
config.mpeg.original = 1;               // 原版标记

// 检查配置有效性
if (shine_check_config(config.wave.samplerate, config.mpeg.bitr) < 0) {
    // 配置不支持
}

// 初始化编码器
shine_t encoder = shine_initialise(&config);
if (!encoder) {
    // 初始化失败
}
```

#### 编码流程

```c
int samples_per_pass = shine_samples_per_pass(encoder);  // 返回1152

// 每次编码固定数量的样本
int16_t pcm_buffer[samples_per_pass * channels];

int written;
unsigned char *mp3_data = shine_encode_buffer_interleaved(encoder, pcm_buffer, &written);
if (written > 0) {
    // mp3_data指向编码数据，大小为written字节
    // 数据在下次调用前有效
}

// 编码完成后刷新缓冲区
mp3_data = shine_flush(encoder, &written);

// 关闭编码器
shine_close(encoder);
```

---

### 2.2 minimp3解码器参数

**头文件：** `decoder/include/minimp3/minimp3.h` 和 `minimp3_ex.h`

#### 核心解码API (minimp3.h)

```c
// 初始化解码器
mp3dec_t mp3d;
mp3dec_init(&mp3d);

// 解码一帧
mp3dec_frame_info_t info;
int samples = mp3dec_decode_frame(&mp3d, mp3_data, mp3_bytes, pcm_out, &info);

// info包含：frame_bytes, channels, hz, layer, bitrate_kbps
```

#### 扩展解码API (minimp3_ex.h) - 推荐使用

```c
mp3dec_file_info_t info;
int ret = mp3dec_load_buf(&mp3d, mp3_data, mp3_size, &info, NULL, NULL);

if (ret == 0 && info.samples > 0) {
    // info.channels  - 声道数
    // info.hz        - 采样率
    // info.layer     - MP3层 (3)
    // info.avg_bitrate_kbps - 平均比特率
    // info.samples   - 总样本数
    // info.buffer     - 解码后的PCM数据 (int16_t)
}
```

#### 解码器错误码

| 错误码 | 含义 |
|-------|------|
| MP3D_E_PARAM   | 参数错误 |
| MP3D_E_MEMORY  | 内存分配失败 |
| MP3D_E_IOERROR | IO错误 |
| MP3D_E_USER    | 用户停止（数据过小）|
| MP3D_E_DECODE  | 解码错误（采样率/层/声道变化）|

---

### 2.3 HAL层参数

#### 文件操作 (hal_file.h)

```c
hal_file_t *file = hal_file_open("audio.mp3", HAL_FILE_READ);
// 读写模式：HAL_FILE_READ, HAL_FILE_WRITE, HAL_FILE_APPEND

hal_file_read(buffer, sizeof(uint8_t), size, file);
hal_file_write(buffer, sizeof(uint8_t), size, file);
hal_file_seek(file, offset, HAL_SEEK_SET);  // SEEK_SET/CUR/END
hal_file_tell(file);
hal_file_eof(file);
hal_file_close(file);
```

#### 音频输出 (hal_audio.h)

```c
// 打开音频输出文件
hal_audio_t *audio = hal_audio_open(sample_rate, channels, 16);
// 或指定文件名
hal_audio_t *audio = hal_audio_open_file(sample_rate, channels, 16, "output.wav");

// 写入PCM数据（样本帧数）
hal_audio_write(audio, pcm_data, frame_count);

// 关闭（自动写入WAV头）
hal_audio_close(audio);
```

#### 内存管理 (hal_memory.h)

```c
// 动态内存模式（默认）- 使用标准malloc/free
// #define HAL_USE_STATIC_MEM  注释掉或设为OFF

// 静态内存模式 - 使用预定义静态堆
// 在CMakeLists.txt中设置：
//   -DHAL_USE_STATIC_MEM=ON
//   -DHAL_STATIC_HEAP_SIZE=131072  (默认256KB)
```

---

## 3. 注意事项

### 3.1 输入要求

**WAV文件格式：**
- 编码器仅支持 **PCM格式** (audio_format = 1)
- 仅支持 **16位** 采样 (bits_per_sample = 16)
- 支持单声道和双声道

**MP3解码：**
- 解码器自动检测MP3格式参数
- 支持MPEG-1 Layer III, MPEG-2 Layer III, MPEG-2.5

### 3.2 内存使用

**动态内存模式：**
- 编码器：~86KB 堆内存
- 解码器：~5KB + 输入文件缓冲区

**静态内存模式 (MCU)：**
- 最小推荐堆大小：**130KB (133120 bytes)**
- 包括：编码器核心结构 (~86KB) + 比特流缓冲 (~16KB) + PCM处理缓冲 (~5KB) + 解码器缓冲 (~5KB) + 安全余量 (~10KB)
- 可通过 `HAL_STATIC_HEAP_SIZE` CMake变量调整

### 3.3 编码器使用注意

1. **输入样本数量**：每次调用 `shine_encode_buffer_interleaved()` 必须提供 `shine_samples_per_pass()` 返回数量的样本（1152帧 × 声道数）

2. **编码数据有效期**：`shine_encode_buffer_interleaved()` 返回的指针在下次调用前有效，需立即使用或复制

3. **刷新缓冲区**：编码结束后必须调用 `shine_flush()` 确保所有数据输出

4. **单声道特殊处理**：单声道输入必须使用 `config.mpeg.mode = MONO`，与 `config.wave.channels = PCM_MONO` 配套

### 3.4 跨平台注意

1. ** endianness**：WAV文件为little-endian，跨平台需注意字节序

2. **线程安全**：编码器实例不可跨线程共享，每个线程需独立创建

3. **MCU平台**：需实现完整的HAL层接口，包括文件、音频、内存和系统函数

### 3.5 编译宏

| 宏 | 说明 |
|----|------|
| `HAVE_STDINT_H` | 启用stdint类型定义 |
| `HAL_USE_STATIC_MEM` | 启用静态内存模式 |
| `HAL_STATIC_HEAP_SIZE` | 静态堆大小（字节）|
| `MINIMP3_NO_STDIO` | 禁用标准IO（解码器）|
| `MINIMP3_FLOAT_OUTPUT` | 浮点输出替代int16_t |

---

## 4. API快速参考

### 编码器 (Shine)

| 函数 | 说明 |
|------|------|
| `shine_set_config_mpeg_defaults()` | 设置默认MPEG参数 |
| `shine_check_config()` | 验证采样率/比特率 |
| `shine_initialise()` | 初始化编码器 |
| `shine_samples_per_pass()` | 获取每帧样本数 |
| `shine_encode_buffer_interleaved()` | 编码交错PCM数据 |
| `shine_flush()` | 刷新编码器缓冲区 |
| `shine_close()` | 关闭编码器释放内存 |

### 解码器 (minimp3)

| 函数 | 说明 |
|------|------|
| `mp3dec_init()` | 初始化解码器 |
| `mp3dec_load_buf()` | 完整MP3文件解码 |
| `mp3dec_decode_frame()` | 单帧解码 |
| `mp3dec_detect_buf()` | 检测是否为MP3 |

### HAL

| 函数 | 说明 |
|------|------|
| `hal_file_open()` | 打开文件 |
| `hal_file_read/write/seek/tell/eof` | 文件操作 |
| `hal_audio_open_file()` | 打开WAV音频输出 |
| `hal_audio_write()` | 写入PCM数据 |
| `hal_malloc/free/calloc/realloc` | 内存分配 |
| `hal_get_tick_ms()` | 获取毫秒计时 |

---

## 5. 示例代码片段

### 完整编码流程

```c
shine_config_t config;
shine_set_config_mpeg_defaults(&config.mpeg);
config.wave.channels = 2;
config.wave.samplerate = 44100;
config.mpeg.bitr = 128;
config.mpeg.mode = JOINT_STEREO;

shine_t encoder = shine_initialise(&config);
int samples_per_pass = shine_samples_per_pass(encoder);
int16_t *pcm = (int16_t *)malloc(samples_per_pass * 2 * sizeof(int16_t));
FILE *out = fopen("output.mp3", "wb");

while (fread(pcm, sizeof(int16_t), samples_per_pass * 2, infile) == samples_per_pass * 2) {
    int written;
    unsigned char *mp3 = shine_encode_buffer_interleaved(encoder, pcm, &written);
    fwrite(mp3, 1, written, out);
}

int written;
unsigned char *mp3 = shine_flush(encoder, &written);
fwrite(mp3, 1, written, out);

shine_close(encoder);
free(pcm);
fclose(out);
```

### 完整解码流程

```c
mp3dec_t mp3d;
mp3dec_init(&mp3d);

FILE *fp = fopen("input.mp3", "rb");
fseek(fp, 0, SEEK_END);
size_t size = ftell(fp);
fseek(fp, 0, SEEK_SET);

uint8_t *mp3 = (uint8_t *)malloc(size);
fread(mp3, 1, size, fp);
fclose(fp);

mp3dec_file_info_t info;
int ret = mp3dec_load_buf(&mp3d, mp3, size, &info, NULL, NULL);

if (ret == 0) {
    // info.buffer 包含解码后的PCM数据
    // info.samples 是总样本数
    // info.channels 是声道数
    // info.hz 是采样率
}

free(mp3);
```
