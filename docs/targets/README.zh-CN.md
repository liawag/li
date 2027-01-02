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

简体中文 | [English](README.md)

## 1. 目的与非目标

> 非规范性摘要：本规范定义 li 的目标分层（Tier 1–Tier 3）、目标三元组（target triple）与目标描述（target description）的约束、各 Tier 的架构与特性矩阵，以及目标特性与配置一致性要求。

- 本规范适用于编译器后端（backend）与目标描述维护者、工具链与发布负责人、平台移植与交叉编译（cross-compilation）维护者，以及验收与门禁维护者。
- 范围：目标分层定义、各 Tier 的目标矩阵、Tier 验收要求、目标描述完整性、目标特性与 `@cfg` 求值一致性、Tier 调整与变更控制。
- 非目标（非规范性说明）：本规范不定义完整的目标描述机器可读格式（计划于 M6 配套给出，见[规范总索引](../README.zh-CN.md)），不定义目标特性命名与语义的完整清单（以语言规格 [11](../language/11-conditional-compilation.zh-CN.md) 为准），也不定义性能与编译速度的数值门槛（见[基准规范](../benchmarks/README.zh-CN.md)）。
- 阅读指南（非规范性）：移植新目标先查阅 §3 与 §7；发布负责人查阅 §4–§6 的目标清单与验证要求；门禁维护者查阅 §7–§8。

- **REQ-TARGET-01**：本文的规范性要求是 §3–§8 中带 `REQ-`、`ERR-`、`BENCH-` 编号的条目；示例与“说明（非规范）”不构成额外要求。
- **REQ-TARGET-02**：本文不得被解释为授予超出 §6 所列的权限；与其他规范冲突时按[术语表](../glossary/README.zh-CN.md) §2.2 的归属划分处理。

## 2. 术语引用

### 2.1 规范用语与术语

- 本文使用 RFC 2119 风格用语：**必须**（MUST）为绝对要求，**不得**（MUST NOT）为绝对禁止，**应该**（SHOULD）可偏离但须记录理由，**可以**（MAY）为可选。标注“非规范性”的说明与理由不构成额外要求。
- 术语以[术语表](../glossary/README.zh-CN.md)为准，包括目标三元组（target triple）、端序（endianness）、宿主平台（host platform）、交叉编译（cross-compilation）与正式门禁（formal gate）。目标描述在 §3.4 中定义。

### 2.2 相关规范

| 规范 | 与本规范的关系 |
|---|---|
| [术语表](../glossary/README.zh-CN.md) | 目标三元组、端序、宿主平台与交叉编译的权威定义。 |
| [目标配置与条件编译](../language/11-conditional-compilation.zh-CN.md) | 目标描述字段、目标特性命名、`@cfg` 谓词与缓存键要求。 |
| [全领域覆盖矩阵](../domains/README.zh-CN.md) | 跨 Tier 验证所属的领域条目与 L3 覆盖要求。 |
| [性能、编译速度与内存基准](../benchmarks/README.zh-CN.md) | 正式门禁的基准机口径与测量基础。 |
| [验收门禁](../gates/README.zh-CN.md) | M4、M6、M10 对目标后端与 Tier 覆盖的门禁要求。 |
| [规范总索引](../README.zh-CN.md) | 目标描述格式等后续规范的排期与效力层级。 |

## 3. 接口契约

本章是本文的接口契约。每个小节对应一条编号条款 `REQ-TARGET-NN`，条款编号与英文版逐一对应；小节内的表格、代码块与规则列表同属该条款。

### 3.1 Tier 定义（REQ-TARGET-10，原 §3）

#### §3.1 Tier 1

- **Tier 1**：正式验收目标。具备自研原生后端、目标文件格式、链接器、启动代码与最小运行时（minimal runtime）；单一宿主可交叉编译全部 Tier 1 目标；每个发布版本必须执行完整测试套件（构建、运行、诊断、ABI 与平台层测试）并记录结果。

#### §3.2 Tier 2

- **Tier 2**：支持目标。具备原生后端口径，必须保证可编译并运行最小程序与基础测试；完整测试套件尽力执行，任何未运行项标“未验证”。可在后续版本提升为 Tier 1。

#### §3.3 Tier 3

- **Tier 3**：社区/实验目标。仅保证目标描述存在且可解析；允许仅有部分后端或仅语法/类型检查；不得作为正式验收目标。提升须通过公开 RFC 并在 `笔记.md` 记录。

#### §3.4 目标标识与目标描述

- 目标三元组是索引键；目标描述（机器可读）包含架构、位宽、端序、ABI、OS 族、指针宽度、目标特性、默认布局与执行环境。目标描述哈希进入缓存键与来源证明（见 [11](../language/11-conditional-compilation.zh-CN.md)）。

### 3.2 Tier 1 目标（REQ-TARGET-11，原 §4）

| 三元组 | 架构 | OS/ABI | 端序 | 指针宽度 | 默认特性 | 验证平台 |
|---|---|---|---|---|---|---|
| `x86_64-unknown-linux-gnu` | x86_64 | Linux / glibc | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128/256`, `unwind`, `alloc`, `std`, `os` | 本地 4 核/8GB + CI |
| `aarch64-unknown-linux-gnu` | aarch64 | Linux / glibc | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128`, `unwind`, `alloc`, `std`, `os` | 本地开发机（aarch64）+ CI |
| `x86_64-pc-windows-msvc` | x86_64 | Windows / MSVC | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128/256`, `unwind`, `alloc`, `std`, `os` | CI（交叉编译 + 运行） |
| `aarch64-apple-darwin` | aarch64 | macOS / Darwin | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128`, `unwind`, `alloc`, `std`, `os` | CI（交叉编译；运行环境按矩阵记录） |

- Tier 1 目标不得依赖外部汇编器、C 编译器或系统链接器生成交付产物；系统调用/平台服务由自研最小运行时封装。
- M4 首个原生后端为 x86_64（至少覆盖 `x86_64-unknown-linux-gnu`）；M6 必须补齐全部 Tier 1 目标的原生后端与自研链接能力。当前仓库在 M1 试点中已提供 `aarch64-unknown-linux-gnu` 的最小自研 ELF 后端（仅 `exit_group` 与整数/布尔子集）。
- Tier 1 应用完整测试套件并记录：目标三元组、目标描述哈希、编译器版本、测试命令、通过/失败数与机器配置。

### 3.3 Tier 2 目标（REQ-TARGET-12，原 §5）

| 三元组 | 架构 | OS/ABI | 端序 | 指针宽度 | 默认特性 | 说明 |
|---|---|---|---|---|---|---|
| `riscv64gc-unknown-linux-gnu` | riscv64 | Linux / glibc | little | 64 | `threads`, `atomic.32/64`, `atomic.fence`, `float.f32/f64`, `unwind`, `alloc`, `std`, `os` | 原生后端 + 交叉编译 |
| `riscv64gc-unknown-none-elf` | riscv64 | 裸机 / ELF | little | 64 | `bare_metal`, `atomic.32/64`, `atomic.fence`, `float.f32/f64` | `panic=abort`，无 `std`/`unwind` |
| `armv7-unknown-linux-gnueabihf` | armv7 | Linux / glibc | little | 32 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `unwind`, `alloc`, `std`, `os` | 原生后端 + 交叉编译 |
| `thumbv7em-none-eabihf` | thumbv7em | 裸机 / EABI | little | 32 | `bare_metal`, `atomic.8..32`, `atomic.fence`, `float.f32` | `panic=abort`，无 `std`/`unwind` |
| `x86_64-unknown-freebsd` | x86_64 | FreeBSD | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128/256`, `unwind`, `alloc`, `std`, `os` | 原生后端 + 交叉编译 |

- Tier 2 目标至少通过：最小可执行程序运行、基础积分/类型/所有权测试子集、目标特性和 `@cfg` 测试；未执行完整套件的能力必须标“未验证”。
- 裸机目标强制 `panic=abort`，不得要求 `unwind`（`LI-TARGET-0003`）。

### 3.4 Tier 3 目标（实验/社区）（REQ-TARGET-13，原 §6）

| 三元组 | 架构 | OS/ABI | 说明 |
|---|---|---|---|
| `loongarch64-unknown-linux-gnu` | loongarch64 | Linux / glibc | 实验性；目标描述与基础代码生成 |
| `powerpc64le-unknown-linux-gnu` | powerpc64le | Linux / glibc | 实验性 |
| `s390x-unknown-linux-gnu` | s390x | Linux / glibc | 实验性 |
| `x86_64-unknown-netbsd` | x86_64 | NetBSD | 实验性 |
| `aarch64-unknown-linux-musl` | aarch64 | Linux / musl | 实验性 |

- Tier 3 目标只要求目标描述可解析与至少通过词法/语法/类型检查；不得声称运行验收。提升到 Tier 2 必须在 `笔记.md` 记录测试证据并更新本表。

### 3.5 目标特性与配置一致性（REQ-TARGET-14，原 §7）

#### §7.1 目标特性与 `@cfg`

- 目标特性命名与语义以语言规格 [11](../language/11-conditional-compilation.zh-CN.md) 为准；编译器**不得**用宿主特性替代目标特性；交叉编译时所有 `@cfg` 求值只读目标描述与显式构建配置。

#### §7.2 目标描述完整性

- 每个目标描述必须声明 `panic` 支持策略、`unwind` 可用性、`alloc`/`std` 可用性、原子宽度、浮点支持、SIMD 宽度与系统能力标志；缺失或互相矛盾的目标描述是 `LI-CFG-0004`。

#### §7.3 变更控制

- 目标描述变更必须同时更新本矩阵、测试与 `笔记.md`；Tier 调整按 R8 处理。

#### §7.4 基准机口径

- 正式性能与编译速度门禁只在 4 核/8GB 的基准机直接执行；本地与 CI 结果仅作回归记录。

## 4. 流程

本章描述使用本规格的操作流程，不新增语义规则。

1. 按 §3 的 Tier 定义标注目标。
2. 维护目标描述（架构、特性、ABI、默认条件）。
3. 按 §7.3 的变更控制修改 Tier 或目标描述。
4. 按 §8 记录符合性证据（矩阵与基准）。

- **REQ-TARGET-40**：实现**必须**按上述流程顺序执行本规格；任一步失败不得产出被验收的构建产物。

## 5. 错误码

- **ERR-TARGET-01**：本文列出的错误行为**必须**以 §5 所示或[错误码注册表](../diagnostics/codes.zh-CN.md)登记的稳定错误码报告；未登记错误码不得出现在发布构建中。

本文不引入独立错误码。下列是 §3 引用的错误码，全部登记在[错误码注册表](../diagnostics/codes.zh-CN.md)，含义以该表为准：

`LI-CFG-0004`, `LI-TARGET-0003`

## 6. 权限

本模块不定义运行时能力，也不新增权限种类。

- **REQ-TARGET-60**：本文条款不得被解释为授予文件、网络、进程或环境变量访问权限；权限授予、声明与强制以[权限模型](../permissions/README.zh-CN.md)为准。

## 7. 量化指标

| 指标 | 目标 | 测量方法 | 样本量 | 口径 | 回退条件 |
|---|---|---|---|---|---|
| 成对条款与标题 | 中英条款 ID 集合相等，标题深度序列一致 | 运行 §9 中的检查脚本 | 全量文档 | 精确计数，缺失即失败 | 任一不一致即门禁失败 |
| 错误码引用 | 正文引用的错误码均在注册表登记 | 运行 §9 中的检查脚本 | 全量错误码 | 精确计数 | 存在未登记码即门禁失败 |
| 性能阈值 | 本文不设数值性能阈值 | 由[基准规范](../benchmarks/README.zh-CN.md)的 `BENCH-*` 条款给出 | 按基准规范 | 按基准规范 | 未实测不得声称通过 |

Tier 2/3 目标未在验收机实测（TBD：缺对应目标硬件与交叉测试记录，解除条件为在 CI 或真实目标上完成构建与运行）。

- **BENCH-TARGET-01**：本文条款数 10 条、契约小节 5 节，中英两侧数量**必须**相等；测量方法为 §9 的脚本计数，样本为全量文档，回退条件为计数不等即失败。

## 8. 兼容版本

- 本文档冻结于 M0（`spec_version: 0.1.0`，状态 `frozen`）；语义变更只能由新 edition 引入，并至少提前一个 edition 给出废弃警告。
- 错误码与错误行为在 1.0.0 前保持稳定；新增或改变错误码**必须**更新[错误码注册表](../diagnostics/codes.zh-CN.md)并保持中英成对。
- **REQ-TARGET-80**：版本变化**必须**按[门禁规范](../gates/README.zh-CN.md)记录证据；未在目标矩阵声明的目标不得被声称为已支持。

## 9. 验收用例

| 用例 | 类型 | 测试 | 通过标准 |
|---|---|---|---|
| AC-TARGET-01 | 自动化脚本 | 运行本节检查脚本比较中英两侧条款 ID、验收用例 ID 与标题深度序列 | 输出 `ok=True` |
| AC-TARGET-02 | 明确测试项 | Tier 1 目标在 4 核/8GB 环境完成构建与测试；Tier 2/3 未实测项显式记录 | 用例全部通过，无未预期失败 |
| AC-TARGET-03 | 自动化脚本 | 检查正文所有错误码均在注册表登记 | 未登记错误码 0 个 |

### 9.1 验证关注点

> 以下为规范性条款的索引性汇总（非规范性），不新增要求；具体约束以正文对应条款为准。

| 主题 | 失败条件 | 规范依据 |
|---|---|---|
| 交叉编译配置 | `@cfg` 读取宿主特性而非目标描述或显式构建配置 | §7.1 |
| 目标描述 | 缺少必需字段或字段矛盾（`LI-CFG-0004`） | §7.2、§3.4 |
| 裸机目标 | 强制 `panic=abort` 仍要求 `unwind`（`LI-TARGET-0003`） | §5 |
| Tier 1 交付产物 | 依赖外部汇编器、C 编译器或系统链接器 | §4 |
| 验证记录 | 未运行完整套件的项目未被标为“未验证”或被声称通过 | §4–§6 |
| Tier 3 提升 | 无测试证据记录于 `笔记.md` 或未更新本表 | §3.3、§6 |

### 9.2 验收检查脚本

```sh
python3 - <<'PY'
import re, sys
en = open('docs/targets/README.md', encoding='utf-8').read()
zh = open('docs/targets/README.zh-CN.md', encoding='utf-8').read()
def ids(t, p):
    return sorted(set(re.findall(p + r'-\d+', t)))
def heads(t):
    d, f = [], False
    for l in t.splitlines():
        if l.startswith('```'):
            f = not f
            continue
        if not f:
            m = re.match(r'^(#{1,6})\s', l)
            if m:
                d.append(len(m.group(1)))
    return d
rc = 'REQ-TARGET'
ac = 'AC-TARGET'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 10
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
