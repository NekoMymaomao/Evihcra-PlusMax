# 更新日志

## 0.1.0

### 新增

- 从 Evihcra 上游拆出精简衍生版，专注 **Plus ≈ 500%** 与 **Max ≈ 10000%** 两档。
- 核心为 C++17 标准 DEFLATE 膨胀：最宽动态 Huffman 表头 + 15-bit 字面量码，不填充无效数据，产物为普通解压软件可直接还原的标准 ZIP。
- 中文文件名写入 UTF-8 标志位（general purpose bit 11）。
- 超过 4 GiB 自动写 ZIP64 本地头 / 中央目录 extra / EOCD + 定位器。
- 流式写盘，内存占用与文件大小无关。
- 命令行支持 `plus` / `max` / 自定义倍率、`-r` 还原、`-h` / `-v`。
- Android JNI 桥（`com.evihcra.plusmax`），暴露 `generate` / `restore`。
- 测试：`test.sh`、`test-zip64.sh`、`tests/smoke.py`（ctest）。

### 说明

- 倍率带 ±5% 抖动，为大致达到而非精确值。
- 未保留上游的 GUI、加密、多格式与多语言资源；若需要完整功能请使用上游 Evihcra。
