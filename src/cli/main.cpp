// Plus/Max 命令行：run_cli 实现。保持与原仓库 Evihcra 的 CLI 分层一致。
#include "plusmax/cli.hpp"
#include "plusmax/core.hpp"
#include "plusmax/version.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace plusmax {

static void usage(const char *exe) {
    std::printf(
        "Evihcra Plus/Max %s — 把文件生成更大的标准 ZIP（Plus≈500%% / Max≈10000%%）\n"
        "\n"
        "用法:\n"
        "  %s <源文件> <输出.zip> <档位>\n"
        "  %s -r <输入.zip> <还原输出>\n"
        "\n"
        "档位:\n"
        "  plus  约 500%%（等价于 times=5）\n"
        "  max   约 10000%%（等价于 times=100）\n"
        "  数字  直接指定目标倍率，如 5、100\n"
        "\n"
        "说明:\n"
        "  产物是标准 ZIP（DEFLATE），任意解压软件均可还原；倍率带 ±5%% 抖动。\n"
        "  -h / --help     显示本帮助\n"
        "  -v / --version  显示版本\n",
        PLUSMAX_VERSION, exe, exe);
}

static std::uint32_t parseTimes(const std::string &s) {
    if (s == "plus" || s == "PLUS" || s == "Plus") return 5;
    if (s == "max"  || s == "MAX"  || s == "Max")  return 100;
    char *end = nullptr;
    unsigned long v = std::strtoul(s.c_str(), &end, 10);
    if (end == s.c_str() || *end != '\0') return 0;
    return (std::uint32_t)v;
}

int run_cli(const std::vector<std::string> &args) {
    std::vector<std::string> a(args.begin() + 1, args.end());
    const char *exe = args.empty() ? "plusmax" : args[0].c_str();

    if (a.empty()) { usage(exe); return 1; }
    if (a.size() == 1 && (a[0] == "-h" || a[0] == "--help")) { usage(exe); return 0; }
    if (a.size() == 1 && (a[0] == "-v" || a[0] == "--version")) {
        std::printf("%s\n", PLUSMAX_VERSION);
        return 0;
    }

    if (a[0] == "-r") {
        if (a.size() != 3) { std::fprintf(stderr, "还原用法: %s -r <输入.zip> <还原输出>\n", exe); return 1; }
        int r = restore(a[1], a[2]);
        std::printf("restore: %s\n", r == 0 ? "OK" : "FAILED");
        return r;
    }

    if (a.size() != 3) { usage(exe); return 1; }
    std::uint32_t times = parseTimes(a[2]);
    if (times == 0) {
        std::fprintf(stderr, "无效档位: %s（应为 plus / max / 数字）\n", a[2].c_str());
        return 1;
    }
    Result r = generate(a[0], a[1], times);
    std::printf("original=%llu archive=%llu ratio=%.4f (%.1f%%) ok=%d\n",
                (unsigned long long)r.original, (unsigned long long)r.archive,
                r.ratio, r.ratio * 100.0, r.ok);
    return r.ok;
}

} // namespace plusmax
