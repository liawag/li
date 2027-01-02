---
title: 平台与架构 Tier 矩阵
document_id: LI-SPEC-TARGETS-001
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: zh-CN
---

# 平台与架构 Tier 矩阵

简体中文 | [English](../../en/targets/README.md)

> 非规范性摘要：本规范定义 li 的目标分层（Tier 1–Tier 3）、目标三元组（target triple）与目标描述（target description）的约束、各 Tier 的架构与特性矩阵，以及目标特性与配置一致性要求。

## 1. 范围、读者与阅读指南

- 本规范适用于编译器后端（backend）与目标描述维护者、工具链与发布负责人、平台移植与交叉编译（cross-compilation）维护者，以及验收与门禁维护者。
- 范围：目标分层定义、各 Tier 的目标矩阵、Tier 验收要求、目标描述完整性、目标特性与 `@cfg` 求值一致性、Tier 调整与变更控制。
- 非目标（非规范性说明）：本规范不定义完整的目标描述机器可读格式（计划于 M6 配套给出，见[规范总索引](../README.md)），不定义目标特性命名与语义的完整清单（以语言规格 [11](../language/11-conditional-compilation.md) 为准），也不定义性能与编译速度的数值门槛（见[基准规范](../benchmarks/README.md)）。
- 阅读指南（非规范性）：移植新目标先查阅 §3 与 §7；发布负责人查阅 §4–§6 的目标清单与验证要求；门禁维护者查阅 §7–§8。

## 2. 规范用语与术语

- 本文使用 RFC 2119 风格用语：**必须**（MUST）为绝对要求，**不得**（MUST NOT）为绝对禁止，**应该**（SHOULD）可偏离但须记录理由，**可以**（MAY）为可选。标注“非规范性”的说明与理由不构成额外要求。
- 术语以[术语表](../glossary/README.md)为准，包括目标三元组（target triple）、端序（endianness）、宿主平台（host platform）、交叉编译（cross-compilation）与正式门禁（formal gate）。目标描述在 §3.4 中定义。

## 3. Tier 定义

### 3.1 Tier 1

- **Tier 1**：正式验收目标。具备自研原生后端、目标文件格式、链接器、启动代码与最小运行时（minimal runtime）；单一宿主可交叉编译全部 Tier 1 目标；每个发布版本必须执行完整测试套件（构建、运行、诊断、ABI 与平台层测试）并记录结果。

### 3.2 Tier 2

- **Tier 2**：支持目标。具备原生后端口径，必须保证可编译并运行最小程序与基础测试；完整测试套件尽力执行，任何未运行项标“未验证”。可在后续版本提升为 Tier 1。

### 3.3 Tier 3

- **Tier 3**：社区/实验目标。仅保证目标描述存在且可解析；允许仅有部分后端或仅语法/类型检查；不得作为正式验收目标。提升须通过公开 RFC 并在 `笔记.md` 记录。

### 3.4 目标标识与目标描述

- 目标三元组是索引键；目标描述（机器可读）包含架构、位宽、端序、ABI、OS 族、指针宽度、目标特性、默认布局与执行环境。目标描述哈希进入缓存键与来源证明（见 [11](../language/11-conditional-compilation.md)）。

## 4. Tier 1 目标

| 三元组 | 架构 | OS/ABI | 端序 | 指针宽度 | 默认特性 | 验证平台 |
|---|---|---|---|---|---|---|
| `x86_64-unknown-linux-gnu` | x86_64 | Linux / glibc | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128/256`, `unwind`, `alloc`, `std`, `os` | 本地 4 核/8GB + CI |
| `aarch64-unknown-linux-gnu` | aarch64 | Linux / glibc | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128`, `unwind`, `alloc`, `std`, `os` | 本地开发机（aarch64）+ CI |
| `x86_64-pc-windows-msvc` | x86_64 | Windows / MSVC | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128/256`, `unwind`, `alloc`, `std`, `os` | CI（交叉编译 + 运行） |
| `aarch64-apple-darwin` | aarch64 | macOS / Darwin | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128`, `unwind`, `alloc`, `std`, `os` | CI（交叉编译；运行环境按矩阵记录） |

- Tier 1 目标不得依赖外部汇编器、C 编译器或系统链接器生成交付产物；系统调用/平台服务由自研最小运行时封装。
- M4 首个原生后端为 x86_64（至少覆盖 `x86_64-unknown-linux-gnu`）；M6 必须补齐全部 Tier 1 目标的原生后端与自研链接能力。当前仓库在 M1 试点中已提供 `aarch64-unknown-linux-gnu` 的最小自研 ELF 后端（仅 `exit_group` 与整数/布尔子集）。
- Tier 1 应用完整测试套件并记录：目标三元组、目标描述哈希、编译器版本、测试命令、通过/失败数与机器配置。

## 5. Tier 2 目标

| 三元组 | 架构 | OS/ABI | 端序 | 指针宽度 | 默认特性 | 说明 |
|---|---|---|---|---|---|---|
| `riscv64gc-unknown-linux-gnu` | riscv64 | Linux / glibc | little | 64 | `threads`, `atomic.32/64`, `atomic.fence`, `float.f32/f64`, `unwind`, `alloc`, `std`, `os` | 原生后端 + 交叉编译 |
| `riscv64gc-unknown-none-elf` | riscv64 | 裸机 / ELF | little | 64 | `bare_metal`, `atomic.32/64`, `atomic.fence`, `float.f32/f64` | `panic=abort`，无 `std`/`unwind` |
| `armv7-unknown-linux-gnueabihf` | armv7 | Linux / glibc | little | 32 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `unwind`, `alloc`, `std`, `os` | 原生后端 + 交叉编译 |
| `thumbv7em-none-eabihf` | thumbv7em | 裸机 / EABI | little | 32 | `bare_metal`, `atomic.8..32`, `atomic.fence`, `float.f32` | `panic=abort`，无 `std`/`unwind` |
| `x86_64-unknown-freebsd` | x86_64 | FreeBSD | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128/256`, `unwind`, `alloc`, `std`, `os` | 原生后端 + 交叉编译 |

- Tier 2 目标至少通过：最小可执行程序运行、基础积分/类型/所有权测试子集、目标特性和 `@cfg` 测试；未执行完整套件的能力必须标“未验证”。
- 裸机目标强制 `panic=abort`，不得要求 `unwind`（`LI-TARGET-0003`）。

## 6. Tier 3 目标（实验/社区）

| 三元组 | 架构 | OS/ABI | 说明 |
|---|---|---|---|
| `loongarch64-unknown-linux-gnu` | loongarch64 | Linux / glibc | 实验性；目标描述与基础代码生成 |
| `powerpc64le-unknown-linux-gnu` | powerpc64le | Linux / glibc | 实验性 |
| `s390x-unknown-linux-gnu` | s390x | Linux / glibc | 实验性 |
| `x86_64-unknown-netbsd` | x86_64 | NetBSD | 实验性 |
| `aarch64-unknown-linux-musl` | aarch64 | Linux / musl | 实验性 |

- Tier 3 目标只要求目标描述可解析与至少通过词法/语法/类型检查；不得声称运行验收。提升到 Tier 2 必须在 `笔记.md` 记录测试证据并更新本表。

## 7. 目标特性与配置一致性

### 7.1 目标特性与 `@cfg`

- 目标特性命名与语义以语言规格 [11](../language/11-conditional-compilation.md) 为准；编译器**不得**用宿主特性替代目标特性；交叉编译时所有 `@cfg` 求值只读目标描述与显式构建配置。

### 7.2 目标描述完整性

- 每个目标描述必须声明 `panic` 支持策略、`unwind` 可用性、`alloc`/`std` 可用性、原子宽度、浮点支持、SIMD 宽度与系统能力标志；缺失或互相矛盾的目标描述是 `LI-CFG-0004`。

### 7.3 变更控制

- 目标描述变更必须同时更新本矩阵、测试与 `笔记.md`；Tier 调整按 R8 处理。

### 7.4 基准机口径

- 正式性能与编译速度门禁只在 ≥16 核/32GB/NVMe 的高配基准机直接执行；本地与 CI 结果仅作回归记录。

## 8. 符合性、失败模式与验收证据

> 以下为规范性条款的索引性汇总（非规范性），不新增要求；具体约束以正文对应条款为准。

| 主题 | 失败条件 | 规范依据 |
|---|---|---|
| 交叉编译配置 | `@cfg` 读取宿主特性而非目标描述或显式构建配置 | §7.1 |
| 目标描述 | 缺少必需字段或字段矛盾（`LI-CFG-0004`） | §7.2、§3.4 |
| 裸机目标 | 强制 `panic=abort` 仍要求 `unwind`（`LI-TARGET-0003`） | §5 |
| Tier 1 交付产物 | 依赖外部汇编器、C 编译器或系统链接器 | §4 |
| 验证记录 | 未运行完整套件的项目未被标为“未验证”或被声称通过 | §4–§6 |
| Tier 3 提升 | 无测试证据记录于 `笔记.md` 或未更新本表 | §3.3、§6 |

## 9. 相关规范

| 规范 | 与本规范的关系 |
|---|---|
| [术语表](../glossary/README.md) | 目标三元组、端序、宿主平台与交叉编译的权威定义。 |
| [目标配置与条件编译](../language/11-conditional-compilation.md) | 目标描述字段、目标特性命名、`@cfg` 谓词与缓存键要求。 |
| [全领域覆盖矩阵](../domains/README.md) | 跨 Tier 验证所属的领域条目与 L3 覆盖要求。 |
| [性能、编译速度与内存基准](../benchmarks/README.md) | 正式门禁的基准机口径与测量基础。 |
| [验收门禁](../gates/README.md) | M4、M6、M10 对目标后端与 Tier 覆盖的门禁要求。 |
| [规范总索引](../README.md) | 目标描述格式等后续规范的排期与效力层级。 |
