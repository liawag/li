# li

**English edition: [README.md](README.md)** · 简体中文版（本文件）

> **当前状态（1.0.0，M10）**：M0（0.1.0）至 M10（1.0.0，标签 `v1.0.0`）按门禁顺序交付并留存证据。当前仓库包含：自研词法/语法/语义/IR/优化器与 x86_64 原生后端、LIOBJ1 目标格式、链接器、启动代码与最小运行时；Tier 1/2 交叉目标；C 标准库/POSIX 兼容运行时（按 `LI-SPEC-STDLIB-001` 清单）；20 个总分类、134 个官方库包与 20 个 L3 代表包；`li` 子命令及 `li-fmt`/`li-lint`/`li-doc`/`li-lsp`/`li-dap` 独立工具；`li bilingual-check`；非 VM 能力沙箱；清单/锁文件/Ed25519 签名/内容寻址包管理/发布/离线安装/审计；双语文档站点生成与检查。最近一次本机验证：Clang Release CTest 24/24；`run_tools_tests.py` 27/27；`run_pkg_tests.py` 36/36；134 包测试全过；`li audit` 134 包 0 失败；100 万行冷编译 1.893 秒 / 峰值 472,100KB；增量编译 p95 90.30ms；本机 4 内核 li/C 几何平均 1.1015；418 个分配失败注入点零崩溃。范围偏差与未验证项（规范 §4.2 完整 10 项基准、Rust 基线、4 核/8GB 基准机、完整语言特性表面）已在 [`docs/quality/m10.zh-CN.md`](docs/quality/m10.zh-CN.md) §5–§6 明示，不声称未运行的检查已通过。
>
> 里程碑记录、验收证据与已知限制索引见 [`docs/quality/README.zh-CN.md`](docs/quality/README.zh-CN.md)。

## 概述

**li**（中文名“李”，日常几乎不使用）面向系统、远程、CLI、服务器、Web、嵌入式、实时、科学计算、AI、脚本、DSL 与自动化。项目坚持自研编译器、后端、目标文件格式、链接器、启动代码与最小运行时，直接生成原生二进制，不引入虚拟机运行时；官方库以 li 编写。

## 规范目标与当前实现边界

- **规范定义的目标**：所有权/借用检查、可选内存模式、全量双语、全 Tier 交叉编译、完整 C/POSIX 兼容层、内容寻址包管理、能力式权限与非 VM 沙箱、LSP/DAP 工具链。
- **当前 1.0.0 已验证实现**：
  - 前端支持 `i32`/`bool`/`()`、函数、`let`/`if`/`while`/`return`/模块、`extern`/`@export`/`@link_name`/`@link`/`@abort_on_unwind`、`@bilingual` 与双语文档注释；不支持结构体、浮点、完整数组/字符串与泛型语法，相关规范条款保留为目标但不在本版承诺范围。
  - x86_64 Linux ELF64 原生后端与优化/内联/缓存/增量编译；aarch64/riscv64/armv7/thumbv7em 等 Tier 目标具备后端与交叉编译验证能力（详见 `docs/quality/m6.zh-CN.md`）。
  - C 标准库/POSIX 兼容层实现 `docs/stdlib/README.zh-CN.md` 列出的符号，其他接口未实现。
  - 134 个官方库包与 20 个 L3 包是**最小可编译接口包**，验证布局、双语、测试与审计契约，不冒充完整领域算法库。
  - 沙箱与包管理当前面向 x86_64 Linux；索引为本地目录布局，不含远程传输；密码学为自研实现并通过标准向量，未做侧信道审计。
- 完整已验证/未验证清单见 `docs/quality/m7.zh-CN.md`、`m8.zh-CN.md`、`m9.zh-CN.md`、`m10.zh-CN.md`（英文为 `.en.md`）。

## 里程碑

| 里程碑 | 版本 | 内容 | 记录 |
|---|---|---|---|
| M0 | 0.1.0 | 规范冻结：语言、双语、领域、Tier、基准、诊断、清单/锁文件、权限、门禁 | [`m0.md`](docs/quality/m0.zh-CN.md) |
| M1 | 0.2.0 | 自研 C 基础库；词法/语法/AST；统一 AST/IR 入口 | [`m1.md`](docs/quality/m1.zh-CN.md) |
| M2 | 0.3.0 | 类型系统、所有权/借用检查、可选内存模式 | [`m2.md`](docs/quality/m2.zh-CN.md) |
| M3 | 0.4.0 | 自研 IR + 内部解释器；全领域语义冒烟 | [`m3.md`](docs/quality/m3.zh-CN.md) |
| M4 | 0.5.0 | 首个原生后端 x86_64；对象格式、链接器、启动代码、最小运行时 | [`m4.md`](docs/quality/m4.zh-CN.md) |
| M5 | 0.6.0 | 优化器、内联、缓存；编译速度/内存/增量实测达标 | [`m5.md`](docs/quality/m5.zh-CN.md) |
| M6 | 0.7.0 | 多架构与全目标交叉编译、`@cfg`、目标描述冻结 | [`m6.md`](docs/quality/m6.zh-CN.md) |
| M7 | 0.8.0 | C 标准库/POSIX 兼容层、FFI 边界、C ABI 与黄金向量 | [`m7.md`](docs/quality/m7.zh-CN.md) |
| M8 | 0.9.0 | 134 个官方库包、工具链（含独立 `li-*`）、双语检查、能力沙箱 | [`m8.md`](docs/quality/m8.zh-CN.md) |
| M9 | 0.10.0 | 严格清单与锁文件、密码学原语、内容寻址包管理、发布/离线安装、审计、文档站点 | [`m9.md`](docs/quality/m9.zh-CN.md) |
| M10 | 1.0.0 | L3 覆盖、性能/编译速度/内存实测、最低设备线、分配失败注入、安全审计、全量回归 | [`m10.md`](docs/quality/m10.zh-CN.md) |

各里程碑出口门禁见 [`docs/gates/README.zh-CN.md`](docs/gates/README.zh-CN.md)。

M3 的内部解释器/字节码仅用于语义冒烟与测试：不安装、不链接进交付的 `li` 二进制，也不是任何目标的执行方式。

## 文档导航

| 文档 | 说明 |
|---|---|
| [`AGENTS.md`](AGENTS.md) | 强制工作规程与文档约定 |
| [`笔记.md`](笔记.md) | 实时笔记、决策日志与验证记录（本地忽略文件，不入库） |
| [`docs/quality/README.zh-CN.md`](docs/quality/README.zh-CN.md) | 文档索引与 M0–M10 里程碑记录 |
| [`docs/README.zh-CN.md`](docs/README.zh-CN.md) | 规范总索引（语言、双语、领域、目标、基准、诊断、清单、权限、门禁、术语） |
| [`docs/quality/m10.zh-CN.md`](docs/quality/m10.zh-CN.md) | 1.0.0 总验收证据、限制与偏差声明 |
| [`docs/manifest/README.zh-CN.md`](docs/manifest/README.zh-CN.md) | 清单、锁文件与包管理格式 |
| [`docs/permissions/README.zh-CN.md`](docs/permissions/README.zh-CN.md) | 权限模型与能力沙箱 |

英文入口为 [`README.md`](README.md)；全部规范与文档集中在 `docs/` 单树：英文文件为 `README.md` 与 `<name>.en.md`，中文文件为 `README.zh-CN.md` 与 `<name>.zh-CN.md`，成对存放在同一目录。

## 目录结构

```
docs/         文档单树：规范模块目录（language、manifest、diagnostics 等）与 quality/ 里程碑记录
docs/quality/ 非规范里程碑记录（m0…m10，中英成对）
src/          编译器与工具链实现（C11/C17）
include/      公共头文件
libs/         官方库包：libs/<总分类>/<子分类>/<包名>/（li.toml、src/、tests/、docs/、li.lock、audit.json）
tests/        单元/集成/端到端/工具/包/分配失败注入测试与夹具
benchmarks/   性能与冷/增量编译基准脚本及内核
scripts/      仓库脚本（生成器、文档检查、目标生成；不进入交付运行路径）
```

## 构建与验证

编译器本体使用 C11/C17。宿主构建以 **Clang + CMake** 为主（Windows 使用 ClangCL；亦支持 GCC）：

```sh
./scripts/build.sh
```

该脚本以 Clang 配置、构建并运行 CTest，生成 `li` 与 `li-fmt`/`li-lint`/`li-doc`/`li-lsp`/`li-dap`。其他测试入口：

| 命令 | 覆盖范围 |
|---|---|
| `ctest --test-dir <build> --output-on-failure` | 全部 CTest：单元测试、`test_crypto`、`alloc_fail`、端到端、FFI、跨目标、诊断、工具套件、包套件 |
| `LI_BIN=<build>/li python3 tests/run_tools_tests.py` | fmt/lint/doc/LSP/DAP/沙箱/双语检查/独立工具 |
| `LI_BIN=<build>/li python3 tests/run_pkg_tests.py` | 清单/锁文件/签名/包构建/发布/安装/篡改拒绝/站点/审计/L3/134 库包 |
| `sh tests/run_tests.sh` | 端到端测试 |
| `sh tests/run_ffi_tests.sh` | FFI 边界、C 兼容运行时与 C ABI 符合性 |
| `sh tests/run_native_smoke.sh` / `sh tests/run_smoke.sh` | 原生与解释器全领域冒烟 |
| `sh tests/run_diagnostics.sh` | 负向诊断 |
| `python3 scripts/check_docs.py` | 双语文档、元数据、链接、标题、措辞与诊断码引用 |
| `<build>/li bilingual-check --root .` | 关键字、诊断目录、路径配对、CLI 帮助、库包别名与文档注释、`unsafe` 安全契约 |
| `<build>/li site --check` / `<build>/li site --out <dir>` | 双语文档站点链接检查与生成 |

M5 编译速度/内存与新增 M10 实测命令：

```sh
LI_BIN=<build>/li taskset -c 0-3 python3 benchmarks/cold_compile_bench.py 3
python3 benchmarks/incremental_compile_bench.py 20 60000 <build>/li
LI_BIN=<build>/li BENCH_BUILD_DIR=<dir> sh benchmarks/run_benchmarks.sh
```

## 命令行入口

| 命令 | 用途 |
|---|---|
| `li check <file.li>` | 前端与语义检查 |
| `li build [options] <file.li> -o <out>` | 原生后端、优化、对象与链接生成 |
| `li fmt` / `li lint` / `li doc` | 格式化、静态检查、文档生成 |
| `li lsp` / `li dap` | JSON-RPC LSP 与 DAP 调试适配器 |
| `li bilingual-check --root <dir>` | 双语一致性机器检查 |
| `li sandbox run [--allow ...] -- <cmd>` | 非 VM 能力沙箱与审计 |
| `li manifest check` / `li lock` / `li update` | 清单与锁文件 |
| `li pkg test\|bench\|pack\|verify\|build` | 包测试、基准、归档、验证、构建来源证明 |
| `li keygen` / `li publish` / `li install` | 密钥、发布到索引、离线/在线安装 |
| `li audit` / `li site` | 安全统计审计与双语文档站点 |

`--version` 输出 `li 1.0.0 (M10)`。

## 一键安装（仅用户家目录）

安装脚本会下载 GitHub Release 归档、校验其 SHA-256，并且仅安装到用户家目录（无需 `sudo`，不安装到全局）。可用 `--version`（Linux）或 `-Version`（Windows）指定版本：

```sh
# Linux（默认安装最新版）
curl -fsSL https://raw.githubusercontent.com/liawag/li/main/install.sh | sh
# 指定版本：语义版本 1.0.0（标签 v1.0.0）
curl -fsSL https://raw.githubusercontent.com/liawag/li/main/install.sh | sh -s -- --version 1.0.0
```

```powershell
# Windows PowerShell（默认安装最新版）
irm https://raw.githubusercontent.com/liawag/li/main/install.ps1 -OutFile install.ps1
.\install.ps1
# 指定版本
.\install.ps1 -Version 1.0.0
```

- Linux/macOS 安装到 `~/.li/versions/<tag>`，启动器为 `~/.li/bin/li`，仅在 `$HOME` 内用户自己的 shell 配置中追加 PATH 行。
- Windows 安装到 `%USERPROFILE%\.li\versions\<tag>`，启动器为 `%USERPROFILE%\.li\bin\li.exe`，仅添加用户级 PATH 项。

支持的二进制宿主目标（20 个）：

| 平台 | 目标 |
|---|---|
| Linux | x86_64、aarch64、armv7、armel、i686、riscv64、ppc64le、ppc64、ppc、s390x、loongarch64、sparc64 |
| Windows | x86_64、i686 |
| Android | arm64-v8a、armeabi-v7a、x86_64、x86 |
| macOS | x86_64、arm64 |

发行归档为全动态链接，包含编译器二进制与打包的共享库（Linux 为 `bin/li` + `lib/libc.so.6`，Windows 为 `bin/li.exe`）；`RUNPATH`（`$ORIGIN/../lib`）自动解析包内依赖。安装脚本保留在仓库内，不作为 Release 附件发布。发布工作流与安装脚本面向编译器宿主二进制；`li build` 生成的目标程序由自研工具链直接写出，不依赖宿主 C 工具链。

## CI 与发布

- `.github/workflows/ci.yml` 在 `ubuntu-26.04` runner 上运行快速原生测试：Clang + CMake 构建、CTest 与安装脚本检查。
- `.github/workflows/release.yml` 负责构建与发布。推送 `v*` 语义版本标签（如 `v1.0.0`）或通过 `workflow_dispatch` 手动指定 `release_tag` 时，构建并测试 Linux x86_64，按工具链文件分组并行构建其余 Linux/Windows/Android 目标与 macOS 目标，生成 `SHA256SUMS`，上传 20 个归档并发布 GitHub Release。

## 许可证

- 编译器与核心工具链：Apache-2.0（见 [`LICENSE`](LICENSE)）。
- 官方库：宽松许可（Apache-2.0 OR MIT，双许可）。

包签名与供应链审计不设付费墙。

## 参与

先读 [`AGENTS.md`](AGENTS.md) 与 [`笔记.md`](笔记.md)。所有文档改动必须同步修改相同相对路径下的中文与英文文件，并在提交前运行 `python3 scripts/check_docs.py` 与 `li bilingual-check --root .`。
