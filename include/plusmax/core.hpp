#pragma once
#include <cstdint>
#include <string>

namespace plusmax {

// 档位：Plus ≈ 500%（times=5），Max ≈ 10000%（times=100）。
// 目标体积带 ±5% 抖动，因此倍率大致达到而不精确。
struct Result {
    std::uint64_t original = 0;  // 原文件字节数
    std::uint64_t archive = 0;   // 生成归档字节数
    double ratio = 0;            // archive / original
    int ok = 1;                  // 0 表示成功
};

// 生成一个标准 ZIP（method=8 DEFLATE），任何解压软件均可还原出原文件。
// times: 目标倍率（5=Plus≈500%，100=Max≈10000%）。
Result generate(const std::string &srcPath, const std::string &outPath, std::uint32_t times);

// 从本工具生成的 ZIP 中还原原文件（raw inflate，兼容 ZIP64）。
// 返回 0 表示成功，负数为错误码。
int restore(const std::string &pkgPath, const std::string &outPath);

} // namespace plusmax
