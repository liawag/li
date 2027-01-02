# li 规范

简体中文 | [English](README.md)

## 1. 范围与非目标

本目录是 li 语言、工具链接口与兼容层的规范集合，规定可观察行为与格式契约；构建、测试与发布流程见[开发指南](../development/README.zh-CN.md)，实现映射见[架构文档](../architecture/README.zh-CN.md)，术语定义见[术语表](../glossary/README.zh-CN.md)。

- **范围内**：词法与文法、类型与内存语义、并发、错误行为、泛型与宏、FFI/ABI、数值与字符串、模块与入口、条件编译、C/POSIX 兼容、目标文件与链接、诊断与错误码、权限与沙箱边界、清单/锁文件格式、目标 Tier、领域覆盖、双语要求与基准方法。
- **非目标**：本索引不重复各模块文档的条款；每条条款的实现状态由测试与发布门禁跟踪，不通过改写规范正文表示。

## 2. 术语与优先级

- 术语与 RFC 2119 用语（**必须 / MUST**、**不得 / MUST NOT**、**应该 / SHOULD**、**可以 / MAY**）以[术语表](../glossary/README.zh-CN.md)为准。
- 冲突时：语言语义以语言规范为准；错误码含义以[错误码注册表](diagnostics/codes.zh-CN.md)为准；格式与接口以[清单](manifest/README.zh-CN.md)与[标准库](stdlib/README.zh-CN.md)规范为准；本索引只描述组织方式。

## 3. 条款编号

稳定条款使用 `REQ-<AREA>-<NN>` 表示要求，`ERR-<AREA>-<NN>` 表示失败条件，`BENCH-<AREA>-<NN>` 表示可测量检查，`AC-<AREA>-<NN>` 表示验收用例。同一编号在中英文版本中指向同一要求；澄清文字时不重新编号。

## 4. 模块登记

| 模块 | 规范文档 | 范围 |
|---|---|---|
| 语言总览 | [language/README.zh-CN.md](language/README.zh-CN.md) | 版本、一致性模型、安全模型、文档地图 |
| 词法 | [language/01-lexical.zh-CN.md](language/01-lexical.zh-CN.md) | 源码编码、记号、标识符、字面量、注释 |
| 语法 | [language/02-grammar.zh-CN.md](language/02-grammar.zh-CN.md) | 文法、声明、表达式、语句、属性 |
| 类型系统 | [language/03-types.zh-CN.md](language/03-types.zh-CN.md) | 类型、推断、转换、trait、布局 |
| 内存模型 | [language/04-memory.zh-CN.md](language/04-memory.zh-CN.md) | 所有权、借用、生命周期、分配模式 |
| 并发 | [language/05-concurrency.zh-CN.md](language/05-concurrency.zh-CN.md) | 线程、原子、内存序、异步边界 |
| 错误处理 | [language/06-errors.zh-CN.md](language/06-errors.zh-CN.md) | panic、结果、分配失败、展开 |
| 泛型与宏 | [language/07-generics-traits-macros.zh-CN.md](language/07-generics-traits-macros.zh-CN.md) | 泛型、trait、声明式/过程宏、CTFE |
| FFI 与 ABI | [language/08-ffi.zh-CN.md](language/08-ffi.zh-CN.md) | C ABI、符号名、接口描述、展开边界 |
| 数值与字符串 | [language/09-numerics-strings.zh-CN.md](language/09-numerics-strings.zh-CN.md) | 整数/浮点语义、文本模型、RTTI、序列化 |
| 模块与入口 | [language/10-modules-entry.zh-CN.md](language/10-modules-entry.zh-CN.md) | 包、模块、可见性、初始化、入口 |
| 条件编译 | [language/11-conditional-compilation.zh-CN.md](language/11-conditional-compilation.zh-CN.md) | `@cfg`、目标特性、构建档位 |
| C 标准库与 POSIX | [stdlib/README.zh-CN.md](stdlib/README.zh-CN.md) | 兼容符号集、运行时对象、错误约定 |
| 链接器与目标文件 | [linker/README.zh-CN.md](linker/README.zh-CN.md) | LIOBJ1 目标格式、静态链接、输出格式 |
| 诊断 | [diagnostics/README.zh-CN.md](diagnostics/README.zh-CN.md) | 诊断对象、排序、退出码、渲染 |
| 错误码 | [diagnostics/codes.zh-CN.md](diagnostics/codes.zh-CN.md) | 已登记的 `LI-<CAT>-<NNNN>` 错误码与前缀 |
| 权限模型 | [permissions/README.zh-CN.md](permissions/README.zh-CN.md) | 能力种类、授予、沙箱边界、工具 IO |
| 清单 | [manifest/README.zh-CN.md](manifest/README.zh-CN.md) | `li.toml` 与 `li.lock` 总览 |
| `li.toml` | [manifest/li-toml.zh-CN.md](manifest/li-toml.zh-CN.md) | 清单模式、字段、校验规则 |
| `li.lock` | [manifest/lockfile.zh-CN.md](manifest/lockfile.zh-CN.md) | 锁文件模式、更新与校验 |
| 目标 | [targets/README.zh-CN.md](targets/README.zh-CN.md) | 目标三元组格式、Tier、特性表 |
| 领域 | [domains/README.zh-CN.md](domains/README.zh-CN.md) | 领域覆盖分类与证据规则 |
| 双语规则 | [bilingual/README.zh-CN.md](bilingual/README.zh-CN.md) | 关键字对等、别名、诊断、文档注释 |
| 基准 | [../benchmarks/README.zh-CN.md](../benchmarks/README.zh-CN.md) | 测量环境、方法、阈值（未实测处标 TBD） |

## 5. 维护规则

- 每篇文档在同一目录内成对存放为 `README.md` + `README.zh-CN.md` 或 `<name>.en.md` + `<name>.zh-CN.md`；不允许 `README.en.md`。
- 两种语言在同一提交内修改，条款 ID、标题结构与配对链接保持一致。
- 新增规范在同一变更中登记到 §4；改变错误码含义时同步更新注册表，并在 `docs/adr/` 记录 ADR、在 `CHANGELOG.md` 记录变更。

## 6. 验收用例

| 用例 | 类型 | 测试 | 通过标准 |
|---|---|---|---|
| AC-SPEC-01 | 自动化脚本 | 运行 `python3 scripts/check_docs.py` | 0 error |
| AC-SPEC-02 | 自动化脚本 | 构建后运行 `<build>/li bilingual-check --root .` | 退出码为 0 |

`AC-SPEC-01` 覆盖链接有效性、文档配对、措辞限制与错误码登记；`AC-SPEC-02` 覆盖全仓配对文件与注册表一致性。
