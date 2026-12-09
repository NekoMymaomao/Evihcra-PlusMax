#!/usr/bin/env python3
"""基础一致性冒烟测试：由 ctest 调用，验证 CLI 生成 / 还原 / 中文名。"""
import argparse, hashlib, os, struct, subprocess, sys, tempfile, zipfile


def run(exe, *args):
    p = subprocess.run([exe, *args], capture_output=True, text=True)
    if p.returncode != 0:
        raise AssertionError(f"命令失败 {args}: {p.stdout}{p.stderr}")
    return p.stdout


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True)
    exe = ap.parse_args().exe
    with tempfile.TemporaryDirectory() as d:
        # 确定性素材
        h = hashlib.sha256(b"plusmax-smoke").digest()
        raw = bytearray()
        while len(raw) < 65536:
            h = hashlib.sha256(h).digest()
            raw += h
        raw = bytes(raw[:65536])
        src = os.path.join(d, "src.bin")
        open(src, "wb").write(raw)

        # Plus
        z5 = os.path.join(d, "plus.zip")
        out5 = run(exe, src, z5, "plus")
        r5 = float(out5.split("ratio=")[1].split()[0])
        assert 4.5 <= r5 <= 5.5, f"Plus 倍率异常 {r5}"
        z = zipfile.ZipFile(z5)
        assert z.testzip() is None
        assert z.read(z.namelist()[0]) == raw

        # Max
        z100 = os.path.join(d, "max.zip")
        out100 = run(exe, src, z100, "max")
        r100 = float(out100.split("ratio=")[1].split()[0])
        assert 90 <= r100 <= 110, f"Max 倍率异常 {r100}"
        assert zipfile.ZipFile(z100).read(zipfile.ZipFile(z100).namelist()[0]) == raw

        # 自带还原
        back = os.path.join(d, "back.bin")
        run(exe, "-r", z5, back)
        assert open(back, "rb").read() == raw

        # 中文名 UTF-8 flag
        cn = os.path.join(d, "测试_中文.bin")
        open(cn, "wb").write(raw)
        zcn = os.path.join(d, "cn.zip")
        run(exe, cn, zcn, "5")
        assert zipfile.ZipFile(zcn).namelist()[0] == "测试_中文.bin"
        assert struct.unpack_from("<H", open(zcn, "rb").read(8), 6)[0] & 0x0800

    print("smoke: OK")


if __name__ == "__main__":
    try:
        main()
    except Exception as e:
        print(f"smoke: FAILED — {e}", file=sys.stderr)
        sys.exit(1)
