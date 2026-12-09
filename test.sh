#!/bin/sh
# plusmax 基础验证：标准解压一致性 / 中文名 UTF-8 / 三工具交叉 / 倍率区间
set -eu
cd "$(dirname "$0")"

echo "[1/7] 编译（分层源码）"
mkdir -p build/generated/plusmax
printf '#pragma once\n#define PLUSMAX_VERSION "0.1.0-test"\n' > build/generated/plusmax/version.hpp
g++ -O2 -std=c++17 -Wall -Wextra -Iinclude -Ibuild/generated \
    -o build/plusmax \
    src/core/archive.cpp src/cli/main.cpp src/cli/entry.cpp -lz

BIN=build/plusmax
TMP=build/test
mkdir -p "$TMP"

echo "[2/7] 准备确定性测试素材"
python3 - "$TMP/src.bin" "$TMP/测试_中文.bin" <<'PY'
import sys, hashlib
def gen(seed):
    h = hashlib.sha256(seed).digest()
    out = bytearray()
    while len(out) < 196608:          # 192 KiB
        h = hashlib.sha256(h).digest()
        out += h
    return bytes(out[:196608])
open(sys.argv[1],'wb').write(gen(b'plusmax'))
open(sys.argv[2],'wb').write(gen(b'plusmax-cn'))
PY

echo "[3/7] 生成 Plus(5) / Max(100)"
P=$("$BIN" "$TMP/src.bin" "$TMP/plus.zip" plus)
M=$("$BIN" "$TMP/src.bin" "$TMP/max.zip" max)
echo "  Plus: $P"
echo "  Max : $M"

echo "[4/7] unzip -t + 解压逐字节一致"
unzip -tqq "$TMP/plus.zip"
rm -rf "$TMP/unz" && mkdir -p "$TMP/unz"
unzip -qq "$TMP/plus.zip" -d "$TMP/unz"
cmp "$TMP/src.bin" "$TMP/unz/src.bin" && echo "  unzip: 逐字节一致 OK"

echo "[5/7] Python zipfile 交叉验证"
python3 - "$TMP/max.zip" "$TMP/src.bin" <<'PY'
import sys, zipfile
z = zipfile.ZipFile(sys.argv[1])
assert z.testzip() is None, "CRC 损坏"
assert z.read(z.namelist()[0]) == open(sys.argv[2],'rb').read(), "内容不一致"
print("  Python zipfile: CRC + 内容一致 OK")
PY

echo "[6/7] 程序自带还原 -r 逐字节一致"
"$BIN" -r "$TMP/plus.zip" "$TMP/restored.bin"
cmp "$TMP/src.bin" "$TMP/restored.bin" && echo "  自还原: 逐字节一致 OK"

echo "[7/7] 中文文件名 UTF-8 flag + 倍率区间"
"$BIN" "$TMP/测试_中文.bin" "$TMP/cn.zip" 5 >/dev/null
python3 - "$TMP/cn.zip" "$TMP/src.bin" "$TMP/plus.zip" "$TMP/max.zip" <<'PY'
import sys, os, struct, zipfile
cn = zipfile.ZipFile(sys.argv[1])
name = cn.namelist()[0]
assert name == '测试_中文.bin', repr(name)
head = open(sys.argv[1],'rb').read(8)
assert struct.unpack_from('<H', head, 6)[0] & 0x0800, "UTF-8 flag 未置位"
print("  中文名 UTF-8 flag + zipfile 读名 OK:", name)
src = os.path.getsize(sys.argv[2])
for path, lo, hi, label in [(sys.argv[3],4.5,5.5,'Plus'),(sys.argv[4],90,110,'Max')]:
    r = os.path.getsize(path)/src
    assert lo <= r <= hi, f"{label} 倍率 {r} 不在 [{lo},{hi}]"
    print(f"  {label} 倍率 {r:.2f} 在区间 OK")
PY

echo "全部通过。"
