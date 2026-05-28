# bnn_sensot — 纯 C 轻量神经网络推理 & 训练框架

面向 MCU / Linux 的极简框架, 分四层:

| 层 | 目录 | 作用 |
|----|------|------|
| 算子层 | operator/ | matmul/add/sub/mul/div/relu... 抽象接口,可换后端 |
| 结构层 | layer/    | dense / conv2d / activation / residual, 静态注册 |
| 计算图层 | graph/  | 用户构图 / 前向 / 反向 |
| 工具层 | utils/    | 内存池(静态/动态) / tensor / optimizer(SGD/Adam) / loss / dataset |

## 构建 (Linux)

```bash
cd bnn_sensot
mkdir build && cd build
cmake ..
make -j
./xor_train
```

## MCU 移植要点

- `-DBNN_USE_STATIC_MEM=ON -DBNN_STATIC_HEAP_SIZE=65536` 启用内置静态堆
- 不支持 GCC `constructor` 时, 在 `main()` 开头调用 `bnn_layers_init_all()`
- 通过 `bnn_op_set_backend()` 接入 CMSIS-NN / DSP / NPU 后端

## 扩展

- 新增层: 写一个 `.c` 文件, 实现 `bnn_layer_vtbl_t` + `BNN_REGISTER_LAYER(name, &vtbl)` 即可
- 新增算子后端: 填充 `bnn_op_backend_t` 函数指针表, 在 `main` 中 `bnn_op_set_backend(&my_be)`
