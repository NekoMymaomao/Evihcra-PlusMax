// CLI 可执行入口（与原仓库 src/cli/entry.cpp 同构）。
#include "plusmax/cli.hpp"
int main(int argc, char **argv) {
    return plusmax::run_cli(std::vector<std::string>(argv, argv + argc));
}
