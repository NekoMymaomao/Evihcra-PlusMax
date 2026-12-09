# Evihcra Plus/Max — 单文件 DEFLATE 膨胀参考实现

> 一个精简、自包含的参考实现：**Plus ≈ 500%**、**Max ≈ 10000%**。
> 思路来自 [Henglie/Evihcra](https://github.com/Henglie/Evihcra)，本仓库是其下游致敬作品，与主仓库无关联。

## 它做什么

把一个文件“反向压缩”成体积更大的**标准 ZIP**：

- 原文件逐字节还原，任何解压软件（unzip / 7z / WinRAR / Python / Java）都能直接打开；
- 多余的体积来自**极其低效但完全符合 RFC1951 的 DEFLATE 编码**，不填充任何无效字节；
- 倍率大致满足但不精确（叠加 ±5% 抖动）。

## 原理

1. 每个 Huffman 块使用“最宽动态表头”：256 个字面量码长 15-bit、块结束符 15-bit，286 个字面量/长度码长 + 30 个距离码长 + 19 个 code-length code 全按最宽码长写出；
2. 每个源字节用一个 15-bit 字面量码编码；
3. 由目标体积反解块数 `k = round((target_bits - D×15) / overhead)`；
4. 目标体积叠加 ±5% 抖动，故倍率只是大致达到。

“拍碎—散落—靠索引拼回”在这个实现里对应 DEFLATE 编码本身：拆成 Huffman 符号、块头带 Huffman 表、标准 inflate 解码还原。

## 特性与合规性

| 项 | 说明 |
|---|---|
| 标准 ZIP | method=8 (DEFLATE)，普通解压软件直接还原，无需特定工具 |
| UTF-8 文件名 | general purpose flag 置 bit 11，中文文件名不乱码 |
| ZIP64 | 超过 4 GiB 自动写 ZIP64 本地头 / 中央目录 extra / EOCD + 定位器 |
| 流式写盘 | 内存恒定，与文件大小无关（45 MB 源 → 4.5 GB 包，内存不增长） |
| 双档 | Plus≈500%、Max≈10000%，±5% 抖动 |

## 编译

依赖：C++17、zlib。

```sh
g++ -O2 -std=c++17 -o plusmax plusmax.cpp -lz
```

Android（JNI，包名 `com.evihcra.plusmax`）：

```sh
$NDK/aarch64-linux-android24-clang++ -O3 -std=c++17 -shared -fPIC \
  -DANDROID -static-libstdc++ -o libplusmax.so plusmax.cpp -lz
```

## 使用

```sh
# 生成：5=Plus(~500%)，100=Max(~10000%)
./plusmax 源文件 输出.zip 5
./plusmax 源文件 输出.zip 100

# 解压：任何标准工具
unzip -t 输出.zip
unzip 输出.zip -d out/

# 可选：程序自带还原（raw inflate，ZIP64 兼容）
./plusmax -r 输出.zip 还原出的文件
```

## 验证

详见 [`test.sh`](test.sh)：普通解压逐字节一致、中文文件名、三工具交叉验证、倍率浮动；`test-zip64.sh` 负责 4 GiB 大包的 ZIP64 结构验证。
