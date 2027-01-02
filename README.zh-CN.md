# li

简体中文 | [English](README.md)

li 是一个自研编译器与工具链，面向静态类型的双语编程语言。它直接生成原生二进制，不使用虚拟机；词法器、语法器、语义检查、IR、优化器、原生后端、目标格式、链接器、启动代码与核心运行时都位于本仓库（`src/` 与 `include/`）。

## 当前状态

当前发布版本：**1.0.1**。

仓库包含编译器与 CLI（`li`）、独立工具（`li-fmt`、`li-lint`、`li-doc`、`li-lsp`、`li-dap`）、x86_64/aarch64/riscv64/armv7/thumbv7em 原生后端、LIOBJ1 目标格式与静态链接器、C/POSIX 兼容运行时对象、能力沙箱、清单/锁文件/包管理、双语文档检查，以及 `libs/` 下的官方包树。

当前实现范围小于完整语言规范。具体而言，前端支持 `i32`/`bool`/`()`、函数、`let`/`if`/`while`/`return`、模块与 FFI 声明；结构体、浮点执行、完整数组/字符串与泛型已在规范中定义，但当前编译器尚未实现。准确边界见 [`docs/architecture/README.zh-CN.md`](docs/architecture/README.zh-CN.md#6-当前实现边界)。

## 构建与测试

编译器主体为 C11，主要构建方式为 Clang + CMake（Linux 同样支持 GCC）：

```sh
./scripts/build.sh
```

等价命令：

```sh
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

更多测试入口：

| 命令 | 覆盖范围 |
|---|---|
| `sh tests/run_tests.sh` | 原生 ELF 端到端用例与诊断 |
| `sh tests/run_ffi_tests.sh` | FFI 边界、C 兼容运行时、C ABI 向量 |
| `sh tests/run_native_smoke.sh` | 原生冒烟用例 |
| `sh tests/run_smoke.sh` | 解释器语义冒烟用例 |
| `sh tests/run_diagnostics.sh` | 负向诊断夹具 |
| `LI_BIN=<build>/li python3 tests/run_tools_tests.py` | 格式化、lint、文档、LSP、DAP、沙箱、双语检查与独立工具 |
| `LI_BIN=<build>/li python3 tests/run_pkg_tests.py` | 清单、锁文件、签名、包、审计与站点 |
| `python3 tests/run_cross_tests.py` | 交叉目标对象与可执行文件格式检查 |
| `LI_BIN=<build>/li python3 tests/run_benchmark_tests.py` | 基准脚本：计时/报告、冷编译/增量编译基准与运行套件冒烟 |
| `python3 scripts/check_docs.py` | 配对、链接、标题、措辞与错误码登记 |
| `<build>/li bilingual-check --root .` | 仓库双语检查 |
| `<build>/li site --check` | 文档站点链接与配对检查 |

详细说明与调试方法见 [`docs/development/README.zh-CN.md`](docs/development/README.zh-CN.md)。

## 命令行入口

| 命令 | 用途 |
|---|---|
| `li check <file.li>` | 前端与语义检查 |
| `li build [选项] <file.li> -o <out>` | 原生后端、目标生成与链接 |
| `li lex`、`li ast`、`li ir` | 编译阶段输出 |
| `li ffi-desc` | 输出 FFI 接口描述 |
| `li fmt`、`li lint`、`li doc` | 格式化、静态检查、文档生成 |
| `li lsp`、`li dap` | JSON-RPC 语言服务器与调试适配器 |
| `li bilingual-check --root <目录>` | 双语一致性检查 |
| `li sandbox run [--allow ...] -- <命令>` | 带审计的能力沙箱 |
| `li manifest check`、`li lock`、`li update` | 清单与锁文件命令 |
| `li pkg test|bench|pack|verify|build` | 包测试、打包、校验与构建来源 |
| `li keygen`、`li publish`、`li install` | 密钥、发布到索引、安装包 |
| `li audit`、`li site`、`li targets` | 审计统计、文档站点、目标描述 |

`li --version` 输出 `li 1.0.1`。

## 安装

安装脚本下载 GitHub Release 归档，校验 SHA-256 后安装到用户主目录，不需要 sudo。`--version` 可指定发布标签或语义化版本（Linux；Windows 为 `-Version`）：

```sh
curl -fsSL https://raw.githubusercontent.com/liawag/li/main/install.sh | sh
curl -fsSL https://raw.githubusercontent.com/liawag/li/main/install.sh | sh -s -- --version 1.0.1
```

```powershell
irm https://raw.githubusercontent.com/liawag/li/main/install.ps1 -OutFile install.ps1
.\install.ps1
.\install.ps1 -Version 1.0.1
```

Linux/macOS 安装到 `~/.li/versions/<tag>`，启动器为 `~/.li/bin/li`；Windows 安装到 `%USERPROFILE%\.li\versions\<tag>`。发布归档包含编译器二进制与运行所需的随附共享库；`li build` 生成的程序由自研工具链直接写出，不依赖宿主 C 工具链。

## 文档

| 文档 | 内容 |
|---|---|
| [`docs/README.zh-CN.md`](docs/README.zh-CN.md) | 文档树导航与阅读顺序 |
| [`docs/specification/README.zh-CN.md`](docs/specification/README.zh-CN.md) | 语言、标准库、链接器、诊断、权限、清单、目标与领域规范 |
| [`docs/architecture/README.zh-CN.md`](docs/architecture/README.zh-CN.md) | 编译管线、模块映射、ABI 引用与实现边界 |
| [`docs/development/README.zh-CN.md`](docs/development/README.zh-CN.md) | 构建、测试、调试、CI、发布与门禁流程 |
| [`docs/benchmarks/README.zh-CN.md`](docs/benchmarks/README.zh-CN.md) | 基准环境与测量方法 |
| [`docs/adr/README.zh-CN.md`](docs/adr/README.zh-CN.md) | 架构决策记录 |
| [`docs/glossary/README.zh-CN.md`](docs/glossary/README.zh-CN.md) | 术语与条款 ID 约定 |
| [`ARCHITECTURE.zh-CN.md`](ARCHITECTURE.zh-CN.md) | 根目录架构摘要 |
| [`CONTRIBUTING.zh-CN.md`](CONTRIBUTING.zh-CN.md) | 贡献流程与检查 |
| [`SECURITY.zh-CN.md`](SECURITY.zh-CN.md) | 漏洞报告与支持版本 |
| [`SUPPORT.zh-CN.md`](SUPPORT.zh-CN.md) | 提问与问题报告渠道 |
| [`CHANGELOG.md`](CHANGELOG.md) | 发布历史与破坏性变更 |

所有文档均在同一目录内按英文与简体中文成对维护。

## CI 与发布

- `.github/workflows/ci.yml` 运行文档检查、安装脚本语法检查，以及原生 Linux x86_64 的 Clang 构建与 CTest。
- `.github/workflows/release.yml` 在 `v*` 标签或手动触发时为支持的宿主目标构建并发布归档，同时生成 `SHA256SUMS`。

## 许可证

编译器与核心工具链：Apache-2.0，见 [`LICENSE`](LICENSE)。`libs/` 下的官方库在其各自的清单文件中声明许可证。
