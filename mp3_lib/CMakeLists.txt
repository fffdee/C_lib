cmake_minimum_required(VERSION 3.10)
project(BanRec C)

# ============================================
# 编译器设置
# ============================================
set(CMAKE_C_COMPILER gcc)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# ============================================
# 平台选项
# ============================================
set(PLATFORM "linux" CACHE STRING "Target platform: linux or mcu")
option(HAL_USE_STATIC_MEM "Use static heap instead of dynamic allocation" OFF)
set(HAL_STATIC_HEAP_SIZE "262144" CACHE STRING "Static heap size in bytes")
option(ENABLE_ALSA "Enable ALSA audio support for mp3_play" ON)

# ============================================
# 编译选项
# ============================================
add_compile_options(-Wall -O2)

# ============================================
# 头文件目录
# ============================================
set(INCLUDE_DIRS
    ${CMAKE_SOURCE_DIR}/hal/include
    ${CMAKE_SOURCE_DIR}/encoder/include
    ${CMAKE_SOURCE_DIR}/decoder/include
    ${CMAKE_SOURCE_DIR}/codec/include
)

# ============================================
# shine MP3编码器源文件
# ============================================
set(SHINE_ENCODER_SRC
    ${CMAKE_SOURCE_DIR}/encoder/src/bitstream.c
    ${CMAKE_SOURCE_DIR}/encoder/src/huffman.c
    ${CMAKE_SOURCE_DIR}/encoder/src/l3bitstream.c
    ${CMAKE_SOURCE_DIR}/encoder/src/l3loop.c
    ${CMAKE_SOURCE_DIR}/encoder/src/l3mdct.c
    ${CMAKE_SOURCE_DIR}/encoder/src/l3subband.c
    ${CMAKE_SOURCE_DIR}/encoder/src/layer3.c
    ${CMAKE_SOURCE_DIR}/encoder/src/reservoir.c
    ${CMAKE_SOURCE_DIR}/encoder/src/tables.c
)

# ============================================
# minimp3 MP3解码器源文件
# ============================================
set(MINIMP3_DECODER_SRC
    ${CMAKE_SOURCE_DIR}/decoder/src/minimp3_impl.c
)

# ============================================
# 编解码抽象层源文件
# ============================================
set(CODEC_SRC
    ${CMAKE_SOURCE_DIR}/codec/src/mp3_encoder.c
    ${CMAKE_SOURCE_DIR}/codec/src/mp3_decoder.c
)

# ============================================
# HAL层源文件
# ============================================
if(PLATFORM STREQUAL "mcu")
    set(HAL_SRC
        ${CMAKE_SOURCE_DIR}/hal/src/mcu/hal_file_mcu.c
        ${CMAKE_SOURCE_DIR}/hal/src/mcu/hal_audio_mcu.c
        ${CMAKE_SOURCE_DIR}/hal/src/mcu/hal_memory_mcu.c
        ${CMAKE_SOURCE_DIR}/hal/src/mcu/hal_platform_memory_mcu.c
        ${CMAKE_SOURCE_DIR}/hal/src/mcu/hal_system_mcu.c
    )
else()
    set(HAL_SRC
        ${CMAKE_SOURCE_DIR}/hal/src/linux/hal_file_linux.c
        ${CMAKE_SOURCE_DIR}/hal/src/linux/hal_audio_linux.c
        ${CMAKE_SOURCE_DIR}/hal/src/linux/hal_memory_linux.c
        ${CMAKE_SOURCE_DIR}/hal/src/linux/hal_system_linux.c
    )
endif()

# ============================================
# 示例程序源文件
# ============================================
set(EXAMPLE_SRC
    ${CMAKE_SOURCE_DIR}/example/mp3_demo.c
)

set(EXAMPLE_PLAY_SRC
    ${CMAKE_SOURCE_DIR}/example/mp3_play.c
)

# ============================================
# 平台库
# ============================================
if(PLATFORM STREQUAL "linux")
    set(PLATFORM_LIBS m)
    if(ENABLE_ALSA)
        set(PLATFORM_LIBS ${PLATFORM_LIBS} asound)
    else()
        add_compile_definitions(MINIMP3_NO_ALSA=1)
    endif()
else()
    set(PLATFORM_LIBS "")
endif()

# ============================================
# 平台宏定义
# ============================================
if(PLATFORM STREQUAL "mcu")
    add_compile_definitions(HAL_PLATFORM_MCU)
else()
    add_compile_definitions(HAL_PLATFORM_LINUX)
endif()

# ============================================
# 构建shine编码器库
# ============================================
add_library(shine STATIC ${SHINE_ENCODER_SRC})
target_include_directories(shine PUBLIC ${CMAKE_SOURCE_DIR}/encoder/include PRIVATE ${CMAKE_SOURCE_DIR}/encoder/src ${CMAKE_SOURCE_DIR}/hal/include)
target_compile_definitions(shine PRIVATE HAVE_STDINT_H)
if(HAL_USE_STATIC_MEM)
    target_compile_definitions(shine PRIVATE HAL_USE_STATIC_MEM HAL_STATIC_HEAP_SIZE=${HAL_STATIC_HEAP_SIZE})
endif()
if(UNIX)
    target_link_libraries(shine PRIVATE m)
endif()

# ============================================
# 构建minimp3解码器库
# ============================================
add_library(minimp3 STATIC ${MINIMP3_DECODER_SRC})
target_include_directories(minimp3 PUBLIC ${CMAKE_SOURCE_DIR}/decoder/include PRIVATE ${CMAKE_SOURCE_DIR}/hal/include)
target_compile_definitions(minimp3 PRIVATE HAVE_STDINT_H)
if(HAL_USE_STATIC_MEM)
    target_compile_definitions(minimp3 PRIVATE HAL_USE_STATIC_MEM HAL_STATIC_HEAP_SIZE=${HAL_STATIC_HEAP_SIZE})
endif()

# ============================================
# 构建HAL库
# ============================================
add_library(hal STATIC ${HAL_SRC})
target_include_directories(hal PUBLIC ${CMAKE_SOURCE_DIR}/hal/include)
if(HAL_USE_STATIC_MEM)
    target_compile_definitions(hal PUBLIC HAL_USE_STATIC_MEM HAL_STATIC_HEAP_SIZE=${HAL_STATIC_HEAP_SIZE})
endif()

# ============================================
# 构建编解码抽象层库
# ============================================
add_library(mp3codec STATIC ${CODEC_SRC})
target_include_directories(mp3codec PUBLIC ${CMAKE_SOURCE_DIR}/codec/include PRIVATE ${CMAKE_SOURCE_DIR}/encoder/include ${CMAKE_SOURCE_DIR}/decoder/include ${CMAKE_SOURCE_DIR}/hal/include)
target_compile_definitions(mp3codec PRIVATE HAVE_STDINT_H)
if(HAL_USE_STATIC_MEM)
    target_compile_definitions(mp3codec PRIVATE HAL_USE_STATIC_MEM HAL_STATIC_HEAP_SIZE=${HAL_STATIC_HEAP_SIZE})
endif()
target_link_libraries(mp3codec PUBLIC shine minimp3 hal)

# ============================================
# 生成可执行文件
# ============================================
add_executable(mp3_demo ${EXAMPLE_SRC})

# ============================================
# mp3_play 播放程序
# ============================================
if(NOT PLATFORM STREQUAL "mcu")
    add_executable(mp3_play ${EXAMPLE_PLAY_SRC})
    target_include_directories(mp3_play PRIVATE ${INCLUDE_DIRS})
    target_link_libraries(mp3_play PRIVATE mp3codec ${PLATFORM_LIBS})
endif()

# ============================================
# 设置头文件目录
# ============================================
target_include_directories(mp3_demo PRIVATE ${INCLUDE_DIRS})

# ============================================
# 链接库
# ============================================
target_link_libraries(mp3_demo PRIVATE mp3codec ${PLATFORM_LIBS})

# ============================================
# 编译信息
# ============================================
message(STATUS "========================================")
message(STATUS "Project: ${PROJECT_NAME}")
message(STATUS "Platform: ${PLATFORM}")
message(STATUS "Compiler: ${CMAKE_C_COMPILER}")
message(STATUS "Static Memory: ${HAL_USE_STATIC_MEM}")
message(STATUS "========================================")
