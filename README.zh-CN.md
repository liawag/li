# li

**English edition: [README.md](README.md)** · 简体中文版（本文件）

**li**（中文名“李”，日常几乎不使用）是一门面向系统、远程、CLI、服务器、Web、嵌入式、实时、科学计算、AI、脚本、DSL、自动化等全部计算领域的通用语言。编译器、后端、目标文件格式、链接器、启动代码与最小运行时全部自研，直接生成原生二进制；官方库源码以 li 编写。

> 当前状态：**M0（规范冻结，0.1.0）**、**M1（基础编译前端，0.2.0）**、**M2（类型系统与所有权，0.3.0）**、**M3（自研 IR 与全领域语义冒烟，0.4.0）**、**M4（首个原生后端 x86_64，0.5.0）**已完成；下一步为 **M5（优化器与性能目标，0.6.0）**。尚无完整可用编译器。
> Current status: **M0 (specification freeze, 0.1.0)**, **M1 (basic compiler frontend, 0.2.0)**, **M2 (type system and ownership, 0.3.0)**, **M3 (self-built IR and all-domain semantic smoke tests, 0.4.0)**, and **M4 (first native backend x86_64, 0.5.0)** are complete; **M5 (optimizer and performance targets, 0.6.0)** is next. Not yet a complete usable compiler.

## 核心特征

- 默认 Rust 式所有权与借用检查，零开销路径；安全区完全定义、无未定义行为；`unsafe` 显式、可审计、可统计。
- 显式可选内存模式：GC、RC、arena、手动；跨模式边界必须显式转换。
- 全量双语：中英关键字、标准库 API、错误、文档、工具链对等；中英混写合法；统一 AST/IR。
- 自研 IR、优化器、原生后端、通用目标格式与链接器；单平台交叉编译全部 Tier 目标；不依赖 LLVM/GCC/Clang 生成代码。
- 完整 C 标准库 + POSIX 兼容层（B3，M7 单列）。
- 默认无中心仓库的包管理：内容寻址、可插拔索引、签名验证默认开启、离线可构建。
- 能力式权限、默认拒绝；不受信任代码在非虚拟机的沙箱中运行；严格禁止虚拟机，全部程序从零自研后端直接编译为原生二进制。
- 工具链自研并兼容 LSP/DAP：`li`、`li-lsp`、`li-dap`、`li-fmt`、`li-lint`、`li-doc`。

## 里程碑

| 里程碑 | 版本 | 内容 |
|---|---|---|
| M0 | 0.1.0 | 规范冻结：语言规格、双语规范、领域矩阵、Tier 矩阵、基准、诊断、清单与锁文件、权限、门禁 |
| M1 | 0.2.0 | 自研 C 基础库；词法/语法/AST；统一 AST/IR 入口 |
| M2 | 0.3.0 | 类型系统、所有权/借用检查、可选内存模式 |
| M3 | 0.4.0 | 自研 IR + 解释器/字节码，全领域语义冒烟 |
| M4 | 0.5.0 | 首个原生后端 x86_64：代码生成、目标格式、链接器、启动代码、最小运行时 |
| M5 | 0.6.0 | 优化器；性能达标（高配基准机） |
| M6 | 0.7.0 | 多架构与单平台全目标交叉编译 |
| M7 | 0.8.0 | 完整 C 标准库 + POSIX 兼容层（B3） |
| M8 | 0.9.0 | 标准库 + FFI + 全领域官方库；工具链 |
| M9 | 0.10.0 | 包管理与生态 |
| M10 | 1.0.0 | 总验收 |

每个 M 的出口门禁见 [`spec/zh-CN/gates/README.md`](spec/zh-CN/gates/README.md)。

## 文档导航

| 文档 | 说明 |
|---|---|
| [`AGENTS.md`](AGENTS.md) | 工作规程（强制） |
| [`笔记.md`](笔记.md) | 实时笔记、决策日志、进度 |
| [`docs/zh-CN/README.md`](docs/zh-CN/README.md) | 文档索引与里程碑记录（M0、M1……） |
| [`spec/zh-CN/README.md`](spec/zh-CN/README.md) | 规范总索引（全部 M0 规范） |

除根目录英文入口 `README.md` 外，英文文档位于 `spec/en/`、`docs/en/` 下与中文树相同的相对路径。

## 目录结构

```
spec/        规范性规范（语言、双语、领域、目标、基准、诊断、清单、权限、门禁、术语）
docs/zh-CN/  文档与里程碑记录；docs/en/ 为其英文树
src/ include/  编译器本体（C11/C17，自 M1 起）
libs/        官方库（li 编写，自 M8 起；结构 libs/<总分类>/<子分类>/<包名>/li.toml + src/）
tools/       li-lsp、li-dap、li-fmt、li-lint、li-doc（自 M8 起）
tests/       测试；benchmarks/ 基准；scripts/ 仓库脚本
```

## 构建与发布

编译器本体用 C11/C17 编写。宿主构建使用 **Clang + CMake**（Windows 使用 ClangCL）：

```sh
./scripts/build.sh
```

该脚本以 Clang 配置并构建 `li` 与测试可执行文件，然后运行 CTest；也可直接用 `./tests/run_tests.sh`、`./tests/run_native_smoke.sh`、`./tests/run_smoke.sh` 与 `./tests/run_diagnostics.sh` 分别运行端到端、原生冒烟、全领域 L0 语义冒烟与负向诊断测试。M3 交付开发期 IR 解释器 `li_interp`（仅内部冒烟与测试工具，不安装、不进入交付的 `li` 二进制，不是任何目标的执行方式）；M4 使 `li build` 通过自研后端、`LIOBJ1` 目标格式、链接器、启动代码与最小运行时直接生成静态 x86_64 Linux ELF 可执行文件，不调用系统 C 工具链；本仓库尚不是完整可用编译器。

### 一键安装（仅用户家目录）

安装脚本会下载 GitHub Release 产物、校验 SHA-256，并且仅安装到用户家目录（无需 `sudo`，不安装到全局）。可用 `--version`（Linux）或 `-Version`（Windows）指定版本：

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
- 支持的二进制（20 个宿主目标）：Linux x86_64、aarch64、armv7、armel、i686、riscv64、ppc64le、ppc64、ppc、s390x、loongarch64、sparc64；Windows x86_64、i686；Android arm64-v8a、armeabi-v7a、x86_64、x86；macOS x86_64、arm64。
- 发行归档为全动态链接，只含二进制与打包的共享库（Linux 为 `bin/li` + `lib/libc.so.6`，Windows 为 `bin/li.exe`）；二进制的 `RUNPATH`（`$ORIGIN/../lib`）自动解析包内依赖。安装脚本保留在仓库内，不作为 Release 附件发布。

### 构建、CI 与发布

CI（`.github/workflows/ci.yml`）在 `ubuntu-26.04` runner 上只运行快速原生测试：Clang + CMake 构建、CTest 与安装脚本检查。构建与发布由 `.github/workflows/release.yml` 负责：推送语义版本标签（如 `v0.5.0`）或通过 `workflow_dispatch` 手动指定 `release_tag` 时，原生构建并测试 Linux x86_64，使用 Clang + CMake 工具链文件分组并行构建其余 11 个 Linux 目标、2 个 Windows 目标与 4 个 Android 目标（NDK），在 `macos-15-intel`/`macos-latest` runner 上构建 2 个 macOS 目标，生成 `SHA256SUMS`，将全部 20 个归档上传为工作流产物并发布为 GitHub Release（使用 `.github/release.yml` 的分类配置自动生成发行说明）。

注意：这些发行二进制是 `li` 编译器自身的宿主构建。M4 的 `li build` 后端生成静态 x86_64 Linux ELF 二进制；完整交叉目标代码生成属于后续里程碑。

## 许可证

- 编译器与核心工具链：Apache-2.0（见 [`LICENSE`](LICENSE)）。
- 标准库：宽松许可（Apache-2.0 OR MIT，双许可）。

包签名与供应链审计不设付费墙。

## 参与

先读 `AGENTS.md` 与 `笔记.md`。所有文档改动必须同步修改相同相对路径下的中文与英文文件。
