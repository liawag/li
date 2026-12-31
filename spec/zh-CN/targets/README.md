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

## 1. 分级定义

- **Tier 1**：正式验收目标。具备自研原生后端、目标文件格式、链接器、启动代码与最小运行时；单一宿主可交叉编译全部 Tier 1 目标；每个发布版本必须执行完整测试套件（构建、运行、诊断、ABI 与平台层测试）并记录结果。
- **Tier 2**：支持目标。具备原生后端口径，必须保证可编译并运行最小程序与基础测试；完整测试套件尽力执行，任何未运行项标“未验证”。可在后续版本提升为 Tier 1。
- **Tier 3**：社区/实验目标。仅保证目标描述存在且可解析；允许仅有部分后端或仅语法/类型检查；不得作为正式验收目标。提升须通过公开 RFC 并在 `笔记.md` 记录。
- 目标三元组是索引键；目标描述（机器可读）包含架构、位宽、端序、ABI、OS 族、指针宽度、目标特性、默认布局与执行环境。目标描述哈希进入缓存键与来源证明（见 11）。

## 2. Tier 1 目标

| 三元组 | 架构 | OS/ABI | 端序 | 指针宽度 | 默认特性 | 验证平台 |
|---|---|---|---|---|---|---|
| `x86_64-unknown-linux-gnu` | x86_64 | Linux / glibc | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128/256`, `unwind`, `alloc`, `std`, `os` | 本地 4 核/8GB + CI |
| `aarch64-unknown-linux-gnu` | aarch64 | Linux / glibc | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128`, `unwind`, `alloc`, `std`, `os` | 本地开发机（aarch64）+ CI |
| `x86_64-pc-windows-msvc` | x86_64 | Windows / MSVC | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128/256`, `unwind`, `alloc`, `std`, `os` | CI（交叉编译 + 运行） |
| `aarch64-apple-darwin` | aarch64 | macOS / Darwin | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128`, `unwind`, `alloc`, `std`, `os` | CI（交叉编译；运行环境按矩阵记录） |

- Tier 1 目标不得依赖外部汇编器、C 编译器或系统链接器生成交付产物；系统调用/平台服务由自研最小运行时封装。
- M4 首个原生后端为 x86_64（至少覆盖 `x86_64-unknown-linux-gnu`）；M6 必须补齐全部 Tier 1 目标的原生后端与自研链接能力。当前仓库在 M1 试点中已提供 `aarch64-unknown-linux-gnu` 的最小自研 ELF 后端（仅 `exit_group` 与整数/布尔子集）。
- Tier 1 应用完整测试套件并记录：目标三元组、目标描述哈希、编译器版本、测试命令、通过/失败数与机器配置。

## 3. Tier 2 目标

| 三元组 | 架构 | OS/ABI | 端序 | 指针宽度 | 默认特性 | 说明 |
|---|---|---|---|---|---|---|
| `riscv64gc-unknown-linux-gnu` | riscv64 | Linux / glibc | little | 64 | `threads`, `atomic.32/64`, `atomic.fence`, `float.f32/f64`, `unwind`, `alloc`, `std`, `os` | 原生后端 + 交叉编译 |
| `riscv64gc-unknown-none-elf` | riscv64 | 裸机 / ELF | little | 64 | `bare_metal`, `atomic.32/64`, `atomic.fence`, `float.f32/f64` | `panic=abort`，无 `std`/`unwind` |
| `armv7-unknown-linux-gnueabihf` | armv7 | Linux / glibc | little | 32 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `unwind`, `alloc`, `std`, `os` | 原生后端 + 交叉编译 |
| `thumbv7em-none-eabihf` | thumbv7em | 裸机 / EABI | little | 32 | `bare_metal`, `atomic.8..32`, `atomic.fence`, `float.f32` | `panic=abort`，无 `std`/`unwind` |
| `x86_64-unknown-freebsd` | x86_64 | FreeBSD | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128/256`, `unwind`, `alloc`, `std`, `os` | 原生后端 + 交叉编译 |

- Tier 2 目标至少通过：最小可执行程序运行、基础积分/类型/所有权测试子集、目标特性和 `@cfg` 测试；未执行完整套件的能力必须标“未验证”。
- 裸机目标强制 `panic=abort`，不得要求 `unwind`（`LI-TARGET-0003`）。

## 4. Tier 3 目标（实验/社区）

| 三元组 | 架构 | OS/ABI | 说明 |
|---|---|---|---|
| `loongarch64-unknown-linux-gnu` | loongarch64 | Linux / glibc | 实验性；目标描述与基础代码生成 |
| `powerpc64le-unknown-linux-gnu` | powerpc64le | Linux / glibc | 实验性 |
| `s390x-unknown-linux-gnu` | s390x | Linux / glibc | 实验性 |
| `x86_64-unknown-netbsd` | x86_64 | NetBSD | 实验性 |
| `aarch64-unknown-linux-musl` | aarch64 | Linux / musl | 实验性 |

- Tier 3 目标只要求目标描述可解析与至少通过词法/语法/类型检查；不得声称运行验收。提升到 Tier 2 必须在 `笔记.md` 记录测试证据并更新本表。

## 5. 目标特性与配置一致性

- 目标特性命名与语义以语言规格 11 为准；编译器**不得**用宿主特性替代目标特性；交叉编译时所有 `@cfg` 求值只读目标描述与显式构建配置。
- 每个目标描述必须声明 `panic` 支持策略、`unwind` 可用性、`alloc`/`std` 可用性、原子宽度、浮点支持、SIMD 宽度与系统能力标志；缺失或互相矛盾的目标描述是 `LI-CFG-0004`。
- 目标描述变更必须同时更新本矩阵、测试与 `笔记.md`；Tier 调整按 R8 处理。
- 基准机口径：正式性能与编译速度门禁只在 ≥16 核/32GB/NVMe 的高配基准机直接执行；本地与 CI 结果仅作回归记录。
