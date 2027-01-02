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

本目录是 li 的规范性规范（normative specification）。规范是活文档：M0 冻结 0.1.0 版；此后任何更改必须记录在 `笔记.md`，并同步修改成对的中文与英文文件（`zh-CN/` 与 `en/` 同相对路径）。

## M0 冻结的规范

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

## M4 新增的规范

| 文档 ID | 主题 | 中文版 | English | 状态 |
|---|---|---|---|---|
| LI-SPEC-LINKER-001 | 目标文件格式与链接器规范 | [linker/README.md](linker/README.md) | [linker/README.md](../en/linker/README.md) | frozen |

## 阅读顺序

1. 术语表 → 2. 门禁 → 3. 语言规格（00–11）→ 4. 双语规范 → 5. 领域、目标、基准 → 6. 诊断、清单/锁文件、权限。

## 规范效力

- 每条规范使用 RFC 2119 用语：**必须 / MUST**、**不得 / MUST NOT**、**应该 / SHOULD**、**可以 / MAY**。
- 规范冲突时，优先级：门禁（`gates`）> 语言规格 > 其他规范 > 本索引说明。
- 基准数字的口径以 `spec/benchmarks/` 为准；里程碑内容以 `spec/gates/` 为准。

## 尚未定稿的规范（由后续里程碑补充）

| 计划文档 | 里程碑 | 说明 |
|---|---|---|
| 标准库 API 规范（core/alloc/std、C 标准库、POSIX） | M2–M7 | 逐模块规范与错误码 |
| 目标描述格式（`targets/database` 机器可读清单） | M6 | 与 Tier 矩阵配套 |
| 包索引协议与绑定生成规范 | M8–M9 | 跨语言封装、签名与审计 |
| 工具协议与格式规范（LSP/DAP、格式化、文档注释） | M8–M10 | 自研实现，兼容标准协议 |
