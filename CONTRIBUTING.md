# 开发与验证

运行版本由 `VERSION` 唯一维护，CMake 用它生成 `plusmax/version.hpp`。本仓库是精简衍生版，仅保留核心与 CLI，不引入上游的 GUI / 加密 / 多格式依赖。

## 构建

需要 C++17、CMake 3.20+、zlib、Ninja。

```sh
cmake --preset native-release
cmake --build build/native-release --parallel 4
ctest --test-dir build/native-release --output-on-failure
./build/native-release/plusmax --help
```

也可直接编译（不生成 version 头时 CLI 的 `--version` 会回退，建议走 CMake）：

```sh
g++ -O2 -std=c++17 -Wall -Wextra -Iinclude -Ibuild/generated \
    -o build/plusmax \
    src/core/archive.cpp src/cli/main.cpp src/cli/entry.cpp -lz
```

## 验证

```sh
sh test.sh           # 基础七项：生成 / unzip / Python / 还原 / 中文名 / 倍率
sh test-zip64.sh     # 4.4 GiB 大包 ZIP64 结构与还原（需要足够磁盘）
```

## Android

用 NDK 交叉编译 `src/android/jni.cpp` + `src/core/archive.cpp`，链接 zlib，输出 `libplusmax.so`。JNI 函数名为
`Java_com_evihcra_plusmax_MainActivity_generate` / `..._restore`。

## 代码风格

遵循上游 `.clang-format`（Google 风格，2 空格缩进）。核心改动请补充对应测试。
