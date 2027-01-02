# li

**English edition: [README.md](README.md)** · 简体中文版（本文件）

> **当前状态**：**M0**（规范冻结，0.1.0）、**M1**（基础编译前端，0.2.0）、**M2**（类型系统与所有权，0.3.0）、**M3**（自研 IR 与全领域语义冒烟，0.4.0）、**M4**（首个原生后端 x86_64，0.5.0）与 **M5**（优化器与性能，0.6.0，标签 `v0.6.0`）已完成。在 4 核/8GB M5 基准机（原生 x86_64、`taskset` 限 4 核）上的实测门禁：100 万行冷编译 1.4–1.9 秒、峰值内存约 447 MB（≤5 秒 / ≤0.5GB）；增量编译在 60,000 行工程 20 次修改下 p95 85.36ms（<100ms）；4 内核性能口径相对 C `-O3` 的几何平均速度比达 1.188（门禁 >1.00 且单项 ≥0.95）；按所有者决定 R8-M5-06，完整 §4.2 基准集与 Rust 基线移至 M10 正式验收前补齐（其语言能力属于 M7/M8 路线图）。**M6**（多架构与交叉编译，0.7.0）进行中：机器可读目标描述管线已冻结并纳入测试，AArch64 Linux 后端已完成 IR→对象→链接→静态 ELF64 全链路，交叉编译产物经 qemu-aarch64 实际运行验证（全部测试用例跨后端退出码等价 24/24；本批修复六项后端/缓存缺陷，含 AArch64 调用约定帧重叠与 split 模式 `fn_symbols` 空指针解引用）；M6 门禁剩余 Windows PE/COFF、Darwin Mach-O、Tier 2 后端与 `@cfg`（见 `docs/{zh-CN,en}/m6.md`）。仓库目前尚不是完整可用的编译器。
>
> 里程碑记录、验收证据与已知限制索引见 [`docs/zh-CN/README.md`](docs/zh-CN/README.md)。

## 概述

**li**（中文名“李”，日常几乎不使用）是一门通用语言，面向系统、远程、CLI、服务器、Web、嵌入式、实时、科学计算、AI、脚本、DSL 与自动化。其编译器、后端、目标文件格式、链接器、启动代码与最小运行时均为自研，直接生成原生二进制；官方库以 li 编写。

## 核心特征

- 默认 Rust 式所有权与借用检查，零开销路径；安全子集完整定义、无未定义行为；`unsafe` 显式、可审计、可统计。
- 显式可选内存模式：GC、RC、arena、手动；跨模式边界必须显式转换。
- 全量双语：中英关键字、标准库 API、错误、文档与工具链对等；中英混写源码合法；统一 AST/IR。
- 自研 IR、优化器、原生后端、通用目标文件格式与链接器；单平台交叉编译全部 Tier 目标；不依赖 LLVM/GCC/Clang 生成代码。
- 完整 C 标准库 + POSIX 兼容层（B3，M7 单列里程碑）。
- 默认无中心仓库的包管理：内容寻址、可插拔索引、签名验证默认开启、离线可构建。
- 能力式权限，默认拒绝；不受信任代码在非虚拟机沙箱中运行；严格禁止虚拟机，全部程序由自研后端直接编译为原生二进制。
- 自研工具链并兼容 LSP/DAP：`li`、`li-lsp`、`li-dap`、`li-fmt`、`li-lint`、`li-doc`。

## 里程碑

| 里程碑 | 版本 | 内容 |
|---|---|---|
| M0 | 0.1.0 | 规范冻结：语言、双语、领域、Tier、基准、诊断、清单/锁文件、权限、门禁 |
| M1 | 0.2.0 | 自研 C 基础库；词法/语法/AST；统一 AST/IR 入口 |
| M2 | 0.3.0 | 类型系统、所有权/借用检查、可选内存模式 |
| M3 | 0.4.0 | 自研 IR + 解释器/字节码，全领域语义冒烟 |
| M4 | 0.5.0 | 首个原生后端 x86_64：代码生成、目标文件格式、链接器、启动代码、最小运行时 |
| M5 | 0.6.0 | 优化器；性能与编译速度/内存达标（4 核/8GB M5 基准机） |
| M6 | 0.7.0 | 多架构与单平台全目标交叉编译 |
| M7 | 0.8.0 | 完整 C 标准库 + POSIX 兼容层（B3） |
| M8 | 0.9.0 | 标准库 + FFI + 全领域官方库；工具链 |
| M9 | 0.10.0 | 包管理与生态 |
| M10 | 1.0.0 | 总验收 |

每个里程碑的出口门禁见 [`spec/zh-CN/gates/README.md`](spec/zh-CN/gates/README.md)。

M3 的 IR 解释器/字节码仅作为开发期内部语义冒烟与测试工具：不被安装、不链接进交付的 `li` 二进制，也不是任何目标的执行方式。参见 [M3 记录](docs/zh-CN/m3.md)。

## 文档导航

| 文档 | 说明 |
|---|---|
| [`AGENTS.md`](AGENTS.md) | 强制工作规程与文档约定 |
| [`笔记.md`](笔记.md) | 实时笔记、决策日志与进度 |
| [`docs/zh-CN/README.md`](docs/zh-CN/README.md) | 文档索引与里程碑记录（M0–M5；后续记录按 `mN.md` 新增） |
| [`spec/zh-CN/README.md`](spec/zh-CN/README.md) | 规范总索引（全部 M0 规范；M4 增补已登记） |

除根目录英文入口 `README.md` 外，英文文档位于 `spec/en/`、`docs/en/` 下，与中文树保持相同相对路径。

## 目录结构

```
spec/        规范性规范（语言、双语、领域、目标、基准、诊断、清单、权限、门禁、术语）
docs/zh-CN/  非规范文档与里程碑记录；docs/en/ 为其英文镜像
src/ include/  编译器本体（C11/C17，自 M1 起）
libs/        官方库（以 li 编写，自 M8 起；结构 libs/<总分类>/<子分类>/<包名>/li.toml + src/）
tools/       li-lsp、li-dap、li-fmt、li-lint、li-doc（自 M8 起）
tests/       测试；benchmarks/ 基准；scripts/ 仓库脚本
```

## 构建与验证

编译器本体使用 C11/C17 编写。宿主构建使用 **Clang + CMake**（Windows 使用 ClangCL）：

```sh
./scripts/build.sh
```

该脚本以 Clang 配置，构建 `li` 与测试可执行文件，并运行 CTest。其他测试入口：

| 命令 | 覆盖范围 |
|---|---|
| `./tests/run_tests.sh` | 端到端测试 |
| `./tests/run_native_smoke.sh` | 原生冒烟测试 |
| `./tests/run_smoke.sh` | 全领域 L0 语义冒烟测试 |
| `./tests/run_diagnostics.sh` | 负向诊断测试 |

M3 的开发期 IR 解释器 `li_interp` 仅作为内部冒烟与测试工具：不被安装、不链接进交付的 `li` 二进制，也不是任何目标的执行方式。M4 的 `li build` 通过自研后端、`LIOBJ1` 目标文件格式、链接器、启动代码与最小运行时直接生成静态 x86_64 Linux ELF 可执行文件，不调用系统 C 工具链。本仓库尚不是完整可用的编译器。

## 一键安装（仅用户家目录）

安装脚本会下载 GitHub Release 归档、校验其 SHA-256，并且仅安装到用户家目录（无需 `sudo`，不安装到全局）。可用 `--version`（Linux）或 `-Version`（Windows）指定版本：

```sh
# Linux（默认安装最新版）
curl -fsSL https://raw.githubusercontent.com/liawag/li/main/install.sh | sh
# 指定版本：语义版本 0.2.0（标签 v0.2.0）
curl -fsSL https://raw.githubusercontent.com/liawag/li/main/install.sh | sh -s -- --version 0.2.0
```

```powershell
# Windows PowerShell（默认安装最新版）
irm https://raw.githubusercontent.com/liawag/li/main/install.ps1 -OutFile install.ps1
.\install.ps1
# 指定版本
.\install.ps1 -Version 0.2.0
```

- Linux/macOS 安装到 `~/.li/versions/<tag>`，启动器为 `~/.li/bin/li`，仅在 `$HOME` 内用户自己的 shell 配置中追加 PATH 行。
- Windows 安装到 `%USERPROFILE%\.li\versions\<tag>`，启动器为 `%USERPROFILE%\.li\bin\li.exe`，仅添加用户级 PATH 项。

支持的二进制（20 个宿主目标）：

| 平台 | 目标 |
|---|---|
| Linux | x86_64、aarch64、armv7、armel、i686、riscv64、ppc64le、ppc64、ppc、s390x、loongarch64、sparc64 |
| Windows | x86_64、i686 |
| Android | arm64-v8a、armeabi-v7a、x86_64、x86 |
| macOS | x86_64、arm64 |

发行归档为全动态链接，只含二进制与打包的共享库（Linux 为 `bin/li` + `lib/libc.so.6`，Windows 为 `bin/li.exe`）；二进制的 `RUNPATH`（`$ORIGIN/../lib`）自动解析包内依赖。安装脚本保留在仓库内，不作为 Release 附件发布。

## CI 与发布

- `.github/workflows/ci.yml` 在 `ubuntu-26.04` runner 上运行快速原生测试：Clang + CMake 构建、CTest 与安装脚本检查。
- `.github/workflows/release.yml` 负责构建与发布。推送 `v*` 语义版本标签（如 `v0.5.0`）或通过 `workflow_dispatch` 手动指定 `release_tag` 时，它原生构建并测试 Linux x86_64，使用 Clang + CMake 工具链文件分组并行构建其余 11 个 Linux 目标、2 个 Windows 目标与 4 个 Android 目标（NDK），在 `macos-15-intel`/`macos-latest` runner 上构建 2 个 macOS 目标，生成 `SHA256SUMS`，将全部 20 个归档上传为工作流产物，并发布为 GitHub Release（使用 `.github/release.yml` 配置的分类自动生成发行说明）。

发行二进制是 `li` 编译器自身的宿主构建。M4 的 `li build` 后端生成静态 x86_64 Linux ELF 二进制；完整交叉目标代码生成属于后续里程碑。

## 许可证

- 编译器与核心工具链：Apache-2.0（见 [`LICENSE`](LICENSE)）。
- 标准库：宽松许可（Apache-2.0 OR MIT，双许可）。

包签名与供应链审计不设付费墙。

## 参与

先读 `AGENTS.md` 与 `笔记.md`。所有文档改动必须同步修改相同相对路径下的中文与英文文件。
