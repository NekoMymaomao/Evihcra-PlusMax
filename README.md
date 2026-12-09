<p align="center"><b>简体中文</b> · <a href="README_EN.md">English</a></p>

<h1 align="center">不压缩包 · Evihcra Plus/Max</h1>

<p align="center"><b>把文件压得更大，还能正常解压。</b><br/>本仓库是 <a href="https://github.com/Henglie/Evihcra">Henglie/Evihcra</a> 的<b>下游精简衍生版</b>，只保留两个档位：Plus ≈ 500%、Max ≈ 10000%。不塞无效数据，使用标准 ZIP，纯本地运行，提供命令行与 Android JNI。</p>

> 本仓库与主仓库无关联，未使用主仓库的白名单打包流程。核心思路完全来自 Evihcra，特此致谢。

## 📥 获取

- 源码：本仓库（`git clone` 后按下方构建）。
- 核心为单文件逻辑、C++17 + zlib，无其它第三方运行依赖。

## ✨ 它能做什么

- 把文件生成 **比原始数据更大** 的**标准 ZIP**，让普通解压软件（winrar、7z、360 解压、WinZip、好压等）正常还原原文件，**逐字节一致**。
- 两个档位：
  - **Plus ≈ 500%**：适合快速验证、演示；
  - **Max ≈ 10000%**：极限膨胀。
- 倍率带 **±5% 抖动**，因此是**大致达到而非精确值**。
- 膨胀来自**极其低效但完全符合 RFC 1951 的 DEFLATE 编码**：每块使用允许的最宽动态 Huffman 表头、每个源字节用 15-bit 字面量码编码；不填充任何无效字节。
- 流式写盘，内存占用恒定：45 MiB 源 → 4.4 GiB 包时峰值内存约 5.7 MB。
- 自动 ZIP64：产物超过 4 GiB 时写入 ZIP64 EOCD 与定位器。
- 中文文件名正确写入 UTF-8 标志位（general purpose flag bit 11）。

## 📐 比例定义

**比例 = 最终 ZIP 大小 ÷ 原始文件大小 × 100%**

`500%` 即压成约五倍大，`10000%` 即约一百倍大。数字越大，反向压缩效果越明显。

## 🚀 怎么用

构建（CMake）：

```sh
cmake --preset native-release
cmake --build build/native-release --parallel 4
ctest --test-dir build/native-release --output-on-failure
./build/native-release/plusmax --help
```

生成与还原：

```sh
# 档位可用 plus / max / 数字
./build/native-release/plusmax 源文件 输出.zip plus   # ≈ 500%
./build/native-release/plusmax 源文件 输出.zip max    # ≈ 10000%
./build/native-release/plusmax 源文件 输出.zip 50     # 自定义目标倍率

# 任意标准工具解压
unzip -t 输出.zip
unzip 输出.zip -d out/

# 程序自带还原（raw inflate，兼容 ZIP64）
./build/native-release/plusmax -r 输出.zip 还原出的文件
```

## 🧪 验证

- `test.sh`：基础七项（编译 / Plus+Max 生成 / unzip 逐字节一致 / Python zipfile 交叉 / 自带还原 / 中文名 UTF-8 / 倍率区间）。
- `test-zip64.sh`：45 MiB → 4.4 GiB 大包，检查 ZIP64 结构并还原比对。
- `tests/smoke.py`：由 ctest 调用的基础冒烟测试。

实测数据（192 KiB 源）：Plus 约 505%，Max 约 10453%，unzip / Python zipfile / 自带还原三方逐字节一致。ZIP64 大包 45 MiB → 4.4 GiB（约 9889%），21 秒完成。

## 🧭 目录结构

与上游 Evihcra 同构，仅保留核心与 CLI：

```
include/plusmax/   core.hpp / cli.hpp  —— 公共接口
src/core/          archive.cpp         —— DEFLATE 膨胀与 ZIP 读写核心
src/cli/           main.cpp / entry.cpp—— 命令行
src/android/       jni.cpp             —— Android JNI 桥
cmake/             版本与构建信息模板
tests/             smoke.py            —— ctest 冒烟测试
test.sh / test-zip64.sh                 —— 独立验证脚本
```

## 🙏 致谢

核心思路完全来自 [Henglie/Evihcra](https://github.com/Henglie/Evihcra)，尤其感谢把"用编码本身的低效性来膨胀、而不是填充无效数据"这条路讲清楚。

## 📄 许可

遵循上游许可 Apache-2.0，详见 [LICENSE](LICENSE)；衍生关系见 [NOTICE](NOTICE)。
