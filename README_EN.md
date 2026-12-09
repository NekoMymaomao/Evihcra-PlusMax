<p align="center"><a href="README.md">简体中文</a> · <b>English</b></p>

<h1 align="center">Evihcra Plus/Max</h1>

<p align="center"><b>Make files larger—and still extract them normally.</b><br/>A downstream, slimmed-down derivative of <a href="https://github.com/Henglie/Evihcra">Henglie/Evihcra</a> with just two tiers: Plus ≈ 500% and Max ≈ 10000%. No meaningless filler, standard ZIP output, fully local, with a CLI and Android JNI.</p>

> This repository is unaffiliated with the upstream project and does not use its allowlisted packaging flow. The core idea comes entirely from Evihcra — thanks.

## ✨ What it does

- Creates **standard ZIP archives larger than the originals**, restorable byte-for-byte by ordinary extraction tools (WinRAR, 7z, etc.).
- Two tiers:
  - **Plus ≈ 500%** — fast verification and demos;
  - **Max ≈ 10000%** — extreme bloat.
- Ratios carry **±5% jitter**: approximately, not exactly, reached.
- Bloat comes from **deliberately inefficient yet RFC 1951-compliant DEFLATE**: each block uses the widest dynamic Huffman header allowed, each source byte is encoded with a 15-bit literal code; no invalid bytes are padded.
- Streaming write with constant memory: 45 MiB source → 4.4 GiB archive at ~5.7 MB peak memory.
- Automatic ZIP64 when output exceeds 4 GiB.
- Correct UTF-8 filename flag (general purpose bit 11) for non-ASCII names.

## 📐 Ratio definition

**ratio = final ZIP size ÷ original size × 100%**

`500%` is about five times larger; `10000%` about one hundred times.

## 🚀 Quick start

```sh
cmake --preset native-release
cmake --build build/native-release --parallel 4
ctest --test-dir build/native-release --output-on-failure

# plus / max / numeric tier
./build/native-release/plusmax src.bin out.zip plus   # ≈ 500%
./build/native-release/plusmax src.bin out.zip max    # ≈ 10000%
unzip -t out.zip
./build/native-release/plusmax -r out.zip restored.bin
```

## 🧪 Verification

`test.sh` (seven basic checks), `test-zip64.sh` (4.4 GiB ZIP64 structure + restore), and `tests/smoke.py` (used by ctest).

## 📄 License

Apache-2.0, following upstream. See [LICENSE](LICENSE) and [NOTICE](NOTICE).
