# Plus / Max 倍率的由来

本仓库的倍率不是靠填充无效字节，而是靠 DEFLATE 编码本身的低效性。设源文件大小为 `D` 字节，目标归档大小为 `T = D × times × jitter`，其中 `jitter ∈ [0.95, 1.05]` 带来 ±5% 抖动。

## 单块开销

每个动态 Huffman 块写入：

- 3 bit 块头（BFINAL + BTYPE=10）；
- HLIT(5) + HDIST(5) + HCLEN(4)；
- 19 个 code-length 码长，各 3 bit = 57 bit；
- 286 个字面量/长度码长与 30 个距离码长，按最宽 code-length 码表写出；
- 块结束符（15 bit）。

核心里 `Book::overhead` 精确统计了这个固定开销 `O`。

## 块数求解

将每个源字节编码为 15-bit 字面量码，则数据位为 `D × 15`。令块数 `k` 满足：

```
k ≈ (T × 8 − D × 15) / O
```

代码用 `k = round((target_bits − D×15) / overhead)`，并夹在 `[1, D]`。块越大，重复写入的宽表头越多，归档越大——这正是膨胀的来源。

## 两档

| 档位 | times | 目标倍率 |
|---|---|---|
| Plus | 5 | ≈ 500% |
| Max | 100 | ≈ 10000% |

由于码长与块数是离散量，且 `jitter` 抖动，实际倍率在目标附近有偏差，故只能"大致达到"。

理论细节见上游 [Evihcra 的上下限证明](https://github.com/Henglie/Evihcra/blob/main/docs/BOUNDS_PROOF.md)。
