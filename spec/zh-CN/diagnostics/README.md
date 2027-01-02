---
title: 诊断规范
document_id: LI-SPEC-DIAG-001
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: zh-CN
---

# 诊断规范

## 摘要

本规范定义 li 诊断（diagnostic）的错误码契约、结构化诊断对象、报告与恢复行为、工具输出格式及退出码。错误码是机器接口，消息文本是呈现层；完整错误码清单见 [`codes.md`](codes.md)。

## 1. 范围、非目标与读者

### 1.1 范围

- 适用于编译器前端与后端、`li check`、`li build` 及工具链（含 JSON/SARIF/LSP 输出）产生的全部诊断。
- 规定错误码与类别的强制约束、诊断对象的最小字段、渲染语言选择、错误数量上限、确定性排序、隐私与双语要求、错误恢复与产物原子性、警告升级规则、工具退出码。
- 本规范使用 RFC 2119 用语（**必须 / MUST**、**不得 / MUST NOT**、**应该 / SHOULD**、**可以 / MAY**）；标注为“非规范说明”的段落不新增要求。

### 1.2 非目标

- 本规范不规定各错误码消息目录的具体措辞；措辞属于呈现层，可在不改变错误码的前提下调整（见 §5.3）。
- 本规范不定义具体 JSON/SARIF/LSP 的完整模式，只规定这些输出**必须**携带的语义字段（见 §5.2）。

### 1.3 读者

面向编译器与工具链实现者、诊断消息目录与本地化维护者、测试用例作者、IDE/LSP 与 CI 集成方，以及审计与验收人员。

### 1.4 术语

| 中文 | English | 含义 |
|---|---|---|
| 诊断 | diagnostic | 编译器或工具输出的报告项，包含错误码、位置、消息与严重级别。 |
| 稳定错误码 | stable error code | 机器接口标识符，格式为 `LI-<CAT>-<NNNN>`（见 §2.1）。 |
| 类别 | category | 错误码中的 `<CAT>` 片段，表示诊断所属领域。 |
| 主要位置 | primary location | 诊断指向的文件、字节偏移、行、列。 |
| 严重级别 | severity | `error`、`warning` 或 `note`。 |
| 呈现层 | presentation layer | 面向人类的消息文本与渲染语言选择。 |
| 恢复 | recovery | 词法/语法错误后同步到安全边界并继续解析的行为。 |
| 截断提示 | truncation notice | 达到错误上限时说明诊断被截断的稳定提示。 |
| lint 警告 | lint warning | 默认不阻止构建、可被提升为错误的检查项。 |

## 2. 错误码与类别

### 2.1 错误码契约

- 每个稳定诊断**必须**携带 `LI-<CAT>-<NNNN>` 错误码（见 [`codes.md`](codes.md)）；错误码是机器接口，消息文本是呈现层。测试**不得**断言本地化消息，只断言错误码与结构化字段。
- 未登记的诊断码**不得**出现在发布构建中；新增诊断**必须**同时登记中英文注册表、消息目录与测试。
- 错误码格式、冻结与复用规则由 [`codes.md`](codes.md) §2 定义；错误码含义的变更**必须**走规范变更并记录于 `笔记.md`（见 §5.3）。

### 2.2 主要类别

主要类别（category）及其含义如下：

| 类别前缀 | 中文名称 | English 名称 | 范围 |
|---|---|---|---|
| `LI-LEX` | 词法 | lexical | 词法分析 |
| `LI-PARSE` | 语法 | syntax | 语法分析 |
| `LI-ATTR` | 属性 | attributes | 属性检查 |
| `LI-TYPE` | 类型 | types | 类型检查 |
| `LI-OWN` | 所有权 | ownership | 所有权检查 |
| `LI-BORROW` | 借用/生命周期 | borrows/lifetimes | 借用与生命周期检查 |
| `LI-CONC` | 并发/原子 | concurrency/atomics | 并发与原子操作 |
| `LI-ERR` | 异常 | exceptions | 异常与抛错规则 |
| `LI-PANIC` | 运行时 panic | runtime panic | 运行时 panic |
| `LI-MEM` | 分配器 | allocator | 分配器与内存 |
| `LI-FFI` | FFI/ABI | FFI/ABI | 外部函数接口与 ABI |
| `LI-TARGET` | 目标配置 | target configuration | 目标配置 |
| `LI-ARITH` | 算术/转换 | arithmetic/conversion | 算术与类型转换 |
| `LI-ENC` | 编码 | encoding | 文本编码 |
| `LI-SERDE` | 序列化 | serialization | 序列化与反序列化 |
| `LI-REFL` | 反射 | reflection | 反射与类型元数据 |
| `LI-TRAIT` | trait 实现 | trait impls | trait 实现检查 |
| `LI-MACRO` | 声明式宏 | declarative macros | 声明式宏 |
| `LI-PROC` | 过程宏 | procedural macros | 过程宏 |
| `LI-CTFE` | 编译期求值 | compile-time evaluation | 编译期求值 |
| `LI-MOD` | 模块/入口 | modules/entry | 模块与入口 |
| `LI-VIS` | 可见性 | visibility | 可见性检查 |
| `LI-NAME` | 名字解析 | name resolution | 名字解析 |
| `LI-CFG` | 条件编译 | conditional compilation | 条件编译与目标特性 |
| `LI-BILINGUAL` | 双语 | bilingual | 双语一致性检查 |
| `LI-LINT` | lint 警告 | lint warnings | lint 检查 |

注册表还登记清单、权限、锁文件与 `unsafe` 相关错误码前缀（见 §7 与 [`codes.md`](codes.md)）。

## 3. 结构化诊断与渲染

### 3.1 诊断对象字段

- 诊断对象**必须**至少包含：稳定错误码、主要位置（文件、字节偏移、行、列）、消息文本（中文与 English 各一份）、严重级别（`error`/`warning`/`note`）、可选标签与帮助文本、可选修复建议、可选关联位置。

### 3.2 渲染语言

- 人类可读渲染由 `--lang zh-CN|en` 选择语言；`--bilingual` 同时输出两种语言；机器可读输出使用稳定 ASCII 键名与枚举值。

## 4. 语义、恢复与 lint 策略

### 4.1 隐私与双语内容

- 诊断**不得**泄露不可见项的存在细节（`LI-VIS-*` 只报告“不可见或不存在”）；**不得**暴露宿主绝对路径（使用相对路径或映射后的虚拟路径）。
- 源码片段按原样显示、不翻译；标签、帮助、修复说明、文档链接标题**必须**双语（见 [`spec/bilingual/README.md`](../bilingual/README.md)）。

### 4.2 恢复与产物原子性

- 恢复策略：词法/语法错误后解析器**必须**同步到安全边界继续；失败阶段**不得**产生部分输出产物（可执行文件、目标文件、缓存条目）。

### 4.3 错误上限与确定性排序

- 同一次编译中，首错之后**必须**继续报告可独立发现的后续错误，直到达到默认错误上限 100；达到上限时**必须**以稳定提示说明截断，不静默丢弃。
- 诊断顺序**必须**确定：按文件路径字节序、再按位置、再按错误码排序；并行编译**不得**改变最终诊断顺序。

### 4.4 警告与 lint 升级

- 警告默认不阻止构建；`@deny(name)` 或构建档位可将指定 lint 升级为错误；发布库默认启用相应严格检查（见 [`spec/bilingual/README.md`](../bilingual/README.md) 与语言规格）。

## 5. 工具输出与退出码

### 5.1 退出码

- `li check` 退出码：0 = 无错误（可有警告）、1 = 有错误、2 = 用法或 IO/内部错误。
- `li build` 仅在无错误时写出产物并返回 0。

### 5.2 机器可读输出

- JSON/SARIF/LSP 输出每条诊断携带完整错误码、位置与双语消息字段；LSP 的 `code` 字段使用稳定错误码字符串。

### 5.3 呈现层稳定性

- 诊断文本是呈现层：修改措辞**不得**改变错误码；改变错误码含义**必须**走规范变更并记录于 `笔记.md`。

## 6. 错误行为汇总

下表汇总 §2–§5 规定的错误行为，便于实现与验收核对；各条要求以正文为准。

| 条件 | 规定行为 | 接口 |
|---|---|---|
| 首次错误之后仍有可独立发现的错误 | 继续报告，直到默认上限 100 | 编译器/`li check` |
| 达到默认错误上限 100 | 输出稳定截断提示，不静默丢弃 | 诊断流 |
| 词法/语法错误 | 解析器同步到安全边界并继续 | 解析器 |
| 任一阶段失败 | 不产生部分可执行文件、目标文件或缓存条目 | 构建流水线 |
| 仅有警告 | `li check` 返回 0，警告默认不阻止构建 | `li check`/`li build` |
| 存在错误 | `li check` 返回 1；`li build` 不写出产物且不返回 0 | `li check`/`li build` |
| 用法、IO 或内部错误 | `li check` 返回 2 | CLI |
| 不可见项访问 | 只报告“不可见或不存在”，不泄露存在细节 | `LI-VIS-*` 诊断 |
| 路径出现在诊断中 | 使用相对路径或映射后的虚拟路径，不暴露宿主绝对路径 | 全部诊断 |
| 并行编译 | 最终诊断顺序仍按文件路径字节序、位置、错误码确定 | 编译器 |

## 7. 错误码注册表

完整列表见 [`codes.md`](codes.md)。当前 M0 冻结条目覆盖正文引用的全部错误码；M1 试点实现新增的诊断码（如 `LI-PARSE-0003`…`0013`、`LI-TYPE-0001`…`0005`）已登记。注册表同时包含 `LI-MANIFEST-*`、`LI-PERM-*`、`LI-LOCK-*` 与 `LI-UNSAFE-*` 条目及其登记里程碑说明。

## 8. 验证与符合性（非规范说明）

- 测试**应该**仅断言错误码与结构化字段，不依赖本地化消息文本（与 §2.1 一致）。
- 消息目录检查**应该**验证每个已登记错误码同时具有 `zh-CN` 与 `en` 两条文本；注册表变更**应该**同步检查中英文 `codes.md`、消息目录与测试。
- 排序与并行测试**应该**覆盖并行编译下诊断输出与串行顺序一致；错误上限测试**应该**覆盖达到 100 条时的截断提示。
- 退出码测试**应该**覆盖 `li check` 的 0/1/2 三种结果及 `li build` 在有错误时不写出产物。
- 上述测试**应该**在对应里程碑门禁中实际运行并记录证据（见 [`spec/gates/README.md`](../gates/README.md)）。

## 9. 相关规范

- 错误码完整清单：[`codes.md`](codes.md)
- 双语要求与文档注释：[`spec/bilingual/README.md`](../bilingual/README.md)
- 语言规格中的错误语义：[`spec/language/06-errors.md`](../language/06-errors.md)
- 权限拒绝诊断：[`spec/permissions/README.md`](../permissions/README.md)
- 里程碑验收门禁：[`spec/gates/README.md`](../gates/README.md)
