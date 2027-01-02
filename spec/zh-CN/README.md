---
title: 规范总索引
document_id: LI-SPEC-INDEX-001
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: zh-CN
---

# li 规范总索引

## 摘要

本目录保存 li 的规范性规范（normative specification）。规范是活文档：M0 冻结 0.1.0 版；此后任何更改**必须**记录在 `笔记.md`，并同步修改成对的中文与英文文件（`zh-CN/` 与 `en/` 同相对路径）。

## 1. 范围、非目标与读者

### 1.1 范围

本索引登记 `spec/` 下的全部规范文档，规定文档元数据格式、规范用语、规范效力优先级与推荐阅读顺序，并列出由后续里程碑补充的计划文档。

### 1.2 非目标

本索引不重复各规范的技术条款。条款的解释与适用以对应规范原文为准；文档之间的效力优先级见 §6。

### 1.3 读者与阅读方式

目标读者包括编译器与运行时实现者、工具链与包管理实现者、规范评审者、审计人员与文档维护者。建议先按 §5 的阅读顺序通读，再通过 §3、§4 的文档 ID 定位中文或英文文件。

## 2. 术语与文档约定

### 2.1 术语

| 中文 | English | 含义 |
|---|---|---|
| 规范文档 | specification document | 以 YAML 元数据开头、声明是否具有规范效力的 Markdown 文档。 |
| 规范性 | normative | 使用 RFC 2119 用语、对实现或验收具有约束力的内容。 |
| 非规范说明 | non-normative | 仅作解释、示例、理由说明或验证指引的内容，不新增要求。 |
| 里程碑 | milestone | 按顺序推进的交付阶段 M0–M10，出口条件由门禁定义。 |
| 门禁 | gate | 里程碑完成前必须满足并留存证据的验收条件。 |
| 文档元数据 | front matter | 文档开头的 YAML 头部，声明标题、文档 ID、状态、里程碑、版本与语言。 |
| 规范效力 | normative force | 多条规范冲突时的适用优先级。 |

### 2.2 文档元数据

每份规范文档以 YAML 头部开始，字段定义遵循 `AGENTS.md` R10：

| 字段 | 取值 | 作用 |
|---|---|---|
| `title` | 标题文本 | 人类可读标题；中文版与英文版分别使用本语言标题。 |
| `document_id` | `LI-SPEC-<AREA>-<NNN>` | 文档唯一标识。 |
| `status` | `draft`、`frozen`、`stable`、`superseded` | 规范生命周期状态。 |
| `milestone` | `M0`–`M10` | 引入该规范的里程碑。 |
| `spec_version` | 语义化版本号 | 规范版本，与文档引入里程碑对应。 |
| `normative` | `true` 或 `false` | 是否具有规范效力。 |
| `language` | `zh-CN` 或 `en` | 文档语言。 |

### 2.3 规范用语与双语对应

每个规范条目使用 RFC 2119 用语：**必须 / MUST**、**不得 / MUST NOT**、**应该 / SHOULD**、**可以 / MAY**（见 §6 与 `AGENTS.md` R9）。标注为“非规范说明”的段落不构成要求。中文与英文文件位于同一相对路径并逐条对等；缺任一语言视为交付缺陷（`AGENTS.md` R2）。

## 3. M0 冻结的规范

| 文档 ID | 主题 | 中文版 | English | 状态 |
|---|---|---|---|---|
| LI-SPEC-GLOSSARY-001 | 术语表 | [glossary/README.md](glossary/README.md) | [glossary/README.md](../en/glossary/README.md) | frozen |
| LI-SPEC-LANG-000 | 语言规格总览与索引 | [language/README.md](language/README.md) | [language/README.md](../en/language/README.md) | frozen |
| LI-SPEC-LANG-010 | 词法与记号 | [language/01-lexical.md](language/01-lexical.md) | [language/01-lexical.md](../en/language/01-lexical.md) | frozen |
| LI-SPEC-LANG-020 | 语法与文法 | [language/02-grammar.md](language/02-grammar.md) | [language/02-grammar.md](../en/language/02-grammar.md) | frozen |
| LI-SPEC-LANG-030 | 类型系统 | [language/03-types.md](language/03-types.md) | [language/03-types.md](../en/language/03-types.md) | frozen |
| LI-SPEC-LANG-040 | 所有权、借用与内存模型 | [language/04-memory.md](language/04-memory.md) | [language/04-memory.md](../en/language/04-memory.md) | frozen |
| LI-SPEC-LANG-050 | 并发与原子 | [language/05-concurrency.md](language/05-concurrency.md) | [language/05-concurrency.md](../en/language/05-concurrency.md) | frozen |
| LI-SPEC-LANG-060 | 错误处理、panic 与分配失败 | [language/06-errors.md](language/06-errors.md) | [language/06-errors.md](../en/language/06-errors.md) | frozen |
| LI-SPEC-LANG-070 | 泛型、trait、宏与编译期求值 | [language/07-generics-traits-macros.md](language/07-generics-traits-macros.md) | [language/07-generics-traits-macros.md](../en/language/07-generics-traits-macros.md) | frozen |
| LI-SPEC-LANG-080 | FFI、ABI 与系统边界 | [language/08-ffi.md](language/08-ffi.md) | [language/08-ffi.md](../en/language/08-ffi.md) | frozen |
| LI-SPEC-LANG-090 | 数值、字符串、反射与序列化 | [language/09-numerics-strings.md](language/09-numerics-strings.md) | [language/09-numerics-strings.md](../en/language/09-numerics-strings.md) | frozen |
| LI-SPEC-LANG-100 | 模块、可见性与入口 | [language/10-modules-entry.md](language/10-modules-entry.md) | [language/10-modules-entry.md](../en/language/10-modules-entry.md) | frozen |
| LI-SPEC-LANG-110 | 目标配置与条件编译 | [language/11-conditional-compilation.md](language/11-conditional-compilation.md) | [language/11-conditional-compilation.md](../en/language/11-conditional-compilation.md) | frozen |
| LI-SPEC-BILINGUAL-001 | 双语规范 | [bilingual/README.md](bilingual/README.md) | [bilingual/README.md](../en/bilingual/README.md) | frozen |
| LI-SPEC-DOMAINS-001 | 全领域覆盖矩阵 | [domains/README.md](domains/README.md) | [domains/README.md](../en/domains/README.md) | frozen |
| LI-SPEC-TARGETS-001 | 平台与架构 Tier 矩阵 | [targets/README.md](targets/README.md) | [targets/README.md](../en/targets/README.md) | frozen |
| LI-SPEC-BENCH-001 | 性能、编译速度与内存基准（第一版） | [benchmarks/README.md](benchmarks/README.md) | [benchmarks/README.md](../en/benchmarks/README.md) | frozen |
| LI-SPEC-DIAG-001 | 诊断规范 | [diagnostics/README.md](diagnostics/README.md) | [diagnostics/README.md](../en/diagnostics/README.md) | frozen |
| LI-SPEC-DIAG-002 | 错误码注册表 | [diagnostics/codes.md](diagnostics/codes.md) | [diagnostics/codes.md](../en/diagnostics/codes.md) | frozen |
| LI-SPEC-MANIFEST-001 | 清单与锁文件总览 | [manifest/README.md](manifest/README.md) | [manifest/README.md](../en/manifest/README.md) | frozen |
| LI-SPEC-MANIFEST-010 | `li.toml` 规范 | [manifest/li-toml.md](manifest/li-toml.md) | [manifest/li-toml.md](../en/manifest/li-toml.md) | frozen |
| LI-SPEC-MANIFEST-020 | 锁文件规范 | [manifest/lockfile.md](manifest/lockfile.md) | [manifest/lockfile.md](../en/manifest/lockfile.md) | frozen |
| LI-SPEC-PERM-001 | 权限模型 | [permissions/README.md](permissions/README.md) | [permissions/README.md](../en/permissions/README.md) | frozen |
| LI-SPEC-GATES-001 | M0–M10 验收门禁 | [gates/README.md](gates/README.md) | [gates/README.md](../en/gates/README.md) | frozen |

M0 里程碑记录见 [`docs/zh-CN/README.md`](../../docs/zh-CN/README.md)。

## 4. M4 新增的规范

| 文档 ID | 主题 | 中文版 | English | 状态 |
|---|---|---|---|---|
| LI-SPEC-LINKER-001 | 目标文件格式与链接器规范 | [linker/README.md](linker/README.md) | [linker/README.md](../en/linker/README.md) | frozen |

## 5. M7 新增的规范

| 文档 ID | 主题 | 中文版 | English | 状态 |
|---|---|---|---|---|
| LI-SPEC-STDLIB-001 | C 标准库与 POSIX 兼容层规范 | [stdlib/README.md](stdlib/README.md) | [stdlib/README.md](../en/stdlib/README.md) | frozen |

## 6. 阅读顺序

1. 术语表 → 2. 门禁 → 3. 语言规格（00–11）→ 4. 双语规范 → 5. 领域、目标、基准 → 6. 诊断、清单/锁文件、权限。

按角色使用时可参考以下重点（非规范说明）：

| 角色 | 建议起点 | 后续阅读 |
|---|---|---|
| 编译器/运行时实现者 | 语言规格（00–11） | 双语、诊断、权限、门禁 |
| 包管理与工具链实现者 | 清单与锁文件、权限 | 诊断、目标、领域 |
| 规范评审与审计人员 | 术语表、门禁 | 全部规范与错误码注册表 |

## 7. 规范效力与优先级

- 每条规范使用 RFC 2119 用语：**必须 / MUST**、**不得 / MUST NOT**、**应该 / SHOULD**、**可以 / MAY**。
- 规范冲突时，优先级：门禁（`gates`）> 语言规格 > 其他规范 > 本索引说明。
- 基准数字的口径以 `spec/benchmarks/` 为准；里程碑内容以 `spec/gates/` 为准。
- 标注为“非规范说明”或“non-normative”的段落用于解释、示例与验证指引，不新增要求，也不削弱其他条款。

## 8. 版本、变更与语言同步

- M0 冻结 0.1.0 版；此后任何更改**必须**记录在 `笔记.md`，并同步修改成对的中文与英文文件（`zh-CN/` 与 `en/` 同相对路径）。
- 新增规范文档**必须**在本索引登记文档 ID、主题、中英文链接与状态。
- 中文版与英文版位于同一相对路径，语义逐条对等；跨语言链接指向另一语言树的同一相对路径（`AGENTS.md` R2）。

## 9. 后续里程碑补充情况（M10 状态）

原计划由后续里程碑补充的规范项，其 M10 交付形式如下（非规范说明；实现记录见 [`docs/zh-CN/m8.md`](../../docs/zh-CN/m8.md)、[`docs/zh-CN/m9.md`](../../docs/zh-CN/m9.md)、[`docs/zh-CN/m10.md`](../../docs/zh-CN/m10.md)）：

| 原计划文档 | 里程碑 | M10 状态 |
|---|---|---|
| 目标描述格式（`targets/database` 机器可读清单） | M6 | 目标描述由 `include/li/target_desc.h` 与 M6 目标描述管线实现，见 [`docs/zh-CN/m6.md`](../../docs/zh-CN/m6.md) |
| 包索引协议与绑定生成规范 | M8–M9 | 清单、锁文件、内容寻址包管理与本地可插拔索引按 [`manifest/`](manifest/README.md) 实现，见 [`docs/zh-CN/m8.md`](../../docs/zh-CN/m8.md) 与 [`docs/zh-CN/m9.md`](../../docs/zh-CN/m9.md)；跨语言绑定由语言规格 08 与 FFI 测试覆盖 |
| 工具协议与格式规范（LSP/DAP、格式化、文档注释） | M8–M10 | 工具链已实现 `li-lsp`、`li-dap`、`li-fmt`、`li-lint`、`li-doc`，见 [`docs/zh-CN/m8.md`](../../docs/zh-CN/m8.md) |

上述三项均以既有规范（语言、清单、权限、双语、诊断）的条款加里程碑实现记录为准，未另行冻结独立规范文档。

## 10. 一致性检查与相关文档（非规范说明）

- 规范自检项由 M0 门禁定义，包括：正文引用的稳定错误码均登记于 [`diagnostics/codes.md`](diagnostics/codes.md)、正文不含被禁止的措辞、无 VM 隔离规范目录或 VM 强制表述残留、内部 Markdown 链接有效（见 [`gates/README.md`](gates/README.md)）。
- 规范目录的完整性与里程碑执行顺序见 [`gates/README.md`](gates/README.md)；术语定义见 [`glossary/README.md`](glossary/README.md)；文档索引见 [`docs/zh-CN/README.md`](../../docs/zh-CN/README.md)。
