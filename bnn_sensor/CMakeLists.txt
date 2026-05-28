cmake_minimum_required(VERSION 3.10)
project(bnn_sensot C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# ============================================
# 选项
# ============================================
set(PLATFORM "linux" CACHE STRING "Target platform: linux or mcu")
option(BNN_USE_STATIC_MEM "Use built-in static heap (for MCU)" OFF)
set(BNN_STATIC_HEAP_SIZE "131072" CACHE STRING "Static heap size in bytes")
option(BNN_BUILD_EXAMPLE "Build example programs" ON)
option(BNN_ENABLE_NATIVE "Enable -march=native for max CPU perf" OFF)

# ============================================
# 编译选项
# ============================================
add_compile_options(-Wall -Wextra -O3 -ffunction-sections -fdata-sections)
if(BNN_ENABLE_NATIVE)
    add_compile_options(-march=native)
endif()
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

if(BNN_USE_STATIC_MEM)
    add_compile_definitions(BNN_USE_STATIC_MEM BNN_STATIC_HEAP_SIZE=${BNN_STATIC_HEAP_SIZE})
endif()
if(PLATFORM STREQUAL "mcu")
    add_compile_definitions(BNN_PLATFORM_MCU)
else()
    add_compile_definitions(BNN_PLATFORM_LINUX)
endif()

set(BNN_INC
    ${CMAKE_CURRENT_SOURCE_DIR}/utils/include
    ${CMAKE_CURRENT_SOURCE_DIR}/operator/include
    ${CMAKE_CURRENT_SOURCE_DIR}/layer/include
    ${CMAKE_CURRENT_SOURCE_DIR}/graph/include
)

# ============================================
# utils 层
# ============================================
set(BNN_UTILS_SRC
    utils/src/bnn_mem.c
    utils/src/bnn_log.c
    utils/src/bnn_tensor.c
    utils/src/bnn_workspace.c
    utils/src/bnn_optimizer.c
    utils/src/bnn_loss.c
    utils/src/bnn_metric.c
    utils/src/bnn_dataset.c
    utils/src/bnn_dataloader.c
)
add_library(bnn_utils STATIC ${BNN_UTILS_SRC})
target_include_directories(bnn_utils PUBLIC ${BNN_INC})
if(UNIX)
    target_link_libraries(bnn_utils PUBLIC m)
endif()

# ============================================
# 算子层
# ============================================
set(BNN_OP_SRC
    operator/src/bnn_op.c
    operator/src/bnn_op_cpu.c
)
add_library(bnn_op STATIC ${BNN_OP_SRC})
target_include_directories(bnn_op PUBLIC ${BNN_INC})
target_link_libraries(bnn_op PUBLIC bnn_utils)

# ============================================
# 结构层 (静态注册)
# ============================================
set(BNN_LAYER_SRC
    layer/src/bnn_layer.c
    layer/src/layer_dense.c
    layer/src/layer_activation.c
    layer/src/layer_residual.c
    layer/src/layer_conv2d.c
    layer/src/layer_batchnorm.c
    layer/src/layer_pool.c
    layer/src/layer_flatten.c
    layer/src/layer_dropout.c
    layer/src/layer_softmax.c
)
add_library(bnn_layer STATIC ${BNN_LAYER_SRC})
target_include_directories(bnn_layer PUBLIC ${BNN_INC})
target_link_libraries(bnn_layer PUBLIC bnn_op bnn_utils)

# ============================================
# 计算图层
# ============================================
add_library(bnn_graph STATIC graph/src/bnn_graph.c)
target_include_directories(bnn_graph PUBLIC ${BNN_INC})
target_link_libraries(bnn_graph PUBLIC bnn_layer bnn_op bnn_utils)

# ============================================
# 示例 (静态注册需 --whole-archive 保留 .o 中的 ctor)
# ============================================
function(bnn_add_example name src)
    add_executable(${name} ${src})
    target_include_directories(${name} PRIVATE ${BNN_INC})
    if(CMAKE_C_COMPILER_ID STREQUAL "GNU" OR CMAKE_C_COMPILER_ID STREQUAL "Clang")
        target_link_libraries(${name} PRIVATE
            -Wl,--whole-archive bnn_layer -Wl,--no-whole-archive
            bnn_graph bnn_op bnn_utils)
    else()
        target_link_libraries(${name} PRIVATE bnn_graph bnn_layer bnn_op bnn_utils)
    endif()
endfunction()

if(BNN_BUILD_EXAMPLE)
    bnn_add_example(xor_train     example/xor_train.c)
    bnn_add_example(classify_mlp  example/classify_mlp.c)
    bnn_add_example(cnn_demo      example/cnn_demo.c)
endif()

message(STATUS "========================================")
message(STATUS "Project:        ${PROJECT_NAME}")
message(STATUS "Platform:       ${PLATFORM}")
message(STATUS "Static memory:  ${BNN_USE_STATIC_MEM}")
message(STATUS "Native arch:    ${BNN_ENABLE_NATIVE}")
message(STATUS "Build example:  ${BNN_BUILD_EXAMPLE}")
message(STATUS "========================================")
