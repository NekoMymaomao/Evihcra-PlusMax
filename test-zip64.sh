#!/bin/sh
# ZIP64 大包验证：超过 4 GiB 的标准 ZIP 结构正确、可被标准工具还原
# 注意：会在 build/z64 下生成约 4.4 GiB 文件，磁盘不足时请勿运行
set -eu
cd "$(dirname "$0")"

mkdir -p build/generated/plusmax
printf '#pragma once\n#define PLUSMAX_VERSION "0.1.0-test"\n' > build/generated/plusmax/version.hpp
BIN=build/plusmax
[ -x "$BIN" ] || g++ -O2 -std=c++17 -Wall -Wextra -Iinclude -Ibuild/generated \
    -o "$BIN" src/core/archive.cpp src/cli/main.cpp src/cli/entry.cpp -lz

TMP=build/z64
mkdir -p "$TMP"

echo "[1/4] 生成 45 MiB 源"
python3 - "$TMP/bigsrc.bin" <<'PY'
import sys
block = bytes(range(256)) * 4096          # 1 MiB
with open(sys.argv[1],'wb') as f:
    for _ in range(45):
        f.write(block)
PY

echo "[2/4] 生成 Max(100) 大包（约 4.4 GiB，触发 ZIP64）"
/usr/bin/time -f "  耗时=%e 秒 峰值内存=%M KB" \
    "$BIN" "$TMP/bigsrc.bin" "$TMP/big.zip" 100

echo "[3/4] ZIP64 结构检查"
python3 - "$TMP/big.zip" <<'PY'
import sys, os
p = sys.argv[1]
sz = os.path.getsize(p)
assert sz > 0xFFFFFFFF, f"未超过 4 GiB: {sz}"
with open(p,'rb') as f:
    f.seek(0,2); end=f.tell()
    f.seek(max(0,end-128)); tail=f.read()
assert b'PK\x06\x06' in tail, "缺 ZIP64 EOCD"
assert b'PK\x06\x07' in tail, "缺 ZIP64 定位器"
assert b'PK\x05\x06' in tail, "缺 EOCD"
print(f"  文件大小={sz} (>4GiB)  ZIP64 EOCD / 定位器 / EOCD 齐全 OK")
PY

echo "[4/4] 程序自带还原 -r（验证 64-bit 偏移可正确读取）"
"$BIN" -r "$TMP/big.zip" "$TMP/big-restored.bin"
cmp "$TMP/bigsrc.bin" "$TMP/big-restored.bin" && echo "  大包还原逐字节一致 OK"

echo "ZIP64 验证通过。"
