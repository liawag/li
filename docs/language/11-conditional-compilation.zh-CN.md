---
title: 目标配置与条件编译
document_id: LI-SPEC-LANG-110
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: zh-CN
---

# 11 目标配置与条件编译

简体中文 | [English](11-conditional-compilation.en.md)

## 1. 目的与非目标

本文档（`LI-SPEC-LANG-110`）是 li 语言 0.1.0 的规范性规格，定义目标三元组（target triple）与机器可读目标描述（target description）、目标特性（target feature）、结构化条件编译谓词（`@cfg`、`@cfg_attr`）、包特性（package feature）开关，以及查询缓存键与构建可复现性约束。本文档在 M0 冻结；目标描述数据库的具体文件格式在 M6 冻结。

- 目标三元组作为 Tier 矩阵索引键；目标描述的内容摘要如何进入全部缓存键与构建来源证明（build provenance）。
- 目标特性的命名空间与可用性语义，以及禁止以宿主特性替代目标特性的规则。
- 条件编译谓词的允许输入、语法形式、确定性与错误分类。
- `@cfg` 与 `@cfg_attr` 的生效时机、删除语义、与宏展开的先后关系。
- 包特性的加性规则、统一过程、保留名与外部接口描述关联。
- 查询缓存键的必含输入与字节级可复现要求。

- 不定义具体目标三元组的寄存器、调用约定或 ABI 细节；这些由 [Tier 矩阵](../targets/README.zh-CN.md) 与目标描述定义。
- 不把条件编译实现为文本预处理器；不提供文本 token 替换、包含指令或文法修改。
- 不定义 `li.toml` 的完整语法；清单字段以 [li.toml 规范](../manifest/li-toml.zh-CN.md) 为准。
- 不定义目标描述数据库的机器可读文件格式（M6 冻结）。

- 编译器前端与宏展开实现者：读 §2、§3 及 [02-grammar.md](02-grammar.zh-CN.md) §8。
- 编译器驱动、缓存与目标描述维护者：读 §1、§5 及 [Tier 矩阵](../targets/README.zh-CN.md)、[锁文件规范](../manifest/lockfile.zh-CN.md)。
- 包作者与构建工程师：读 §2–§4 及 [li.toml 规范](../manifest/li-toml.zh-CN.md)。
- 审计与门禁评审者：读 §5、§6、§8 及 [权限模型](../permissions/README.zh-CN.md)、[诊断规范](../diagnostics/README.zh-CN.md)。

- **REQ-CFG-01**：本文的规范性要求是 §3–§8 中带 `REQ-`、`ERR-`、`BENCH-` 编号的条目；示例与“说明（非规范）”不构成额外要求。
- **REQ-CFG-02**：本文不得被解释为授予超出 §6 所列的权限；与其他规范冲突时按[术语表](../glossary/README.zh-CN.md) §2.2 的归属划分处理。

## 2. 术语引用

### 2.1 规范用语与术语

本文档遵循 `AGENTS.md` R9 的 RFC 2119 用语：**必须 / MUST**、**不得 / MUST NOT**、**应该 / SHOULD**、**可以 / MAY**。第 1–6 节为规范性条款；标注“说明（非规范）”的段落、代码示例及第 7–9 节的汇总、验证建议与链接不引入新要求。

| 术语 | English | 含义 |
|---|---|---|
| 目标三元组 | target triple | `<arch>-<vendor>-<os>-<abi>` 形式的目标标识，Tier 矩阵索引键。 |
| 目标描述 | target description | 机器可读的目标属性与特性集合，带内容摘要。 |
| 目标特性 | target feature | 目标描述声明的布尔能力，按命名空间分组。 |
| 条件编译 | conditional compilation | 依据显式构建配置在语法树节点粒度保留或删除代码的机制。 |
| 包特性 | package feature | 清单 `[features]` 中声明的加性布尔开关。 |
| 构建档位 | build profile | `debug`、`release`、`aggressive` 之一。 |
| 查询缓存键 | query cache key | 标识查询结果全部输入集合的键。 |
| 交叉编译 | cross-compilation | 在主机平台生成不同目标平台产物的编译。 |

### 2.2 相关规范

- [01-lexical.md](01-lexical.zh-CN.md)：记号与属性词法基础。
- [02-grammar.md](02-grammar.zh-CN.md)：`@cfg`、`@cfg_attr` 的允许位置与属性文法。
- [07-generics-traits-macros.md](07-generics-traits-macros.zh-CN.md)：过程宏声明、查询缓存与可复现性。
- [08-ffi.md](08-ffi.zh-CN.md)：外部接口描述记录特性与 `@cfg` 条件。
- [09-numerics-strings.md](09-numerics-strings.zh-CN.md)：`float.*`、`simd.*` 目标特性语义。
- [Tier 矩阵](../targets/README.zh-CN.md)、[li.toml 规范](../manifest/li-toml.zh-CN.md)、[锁文件规范](../manifest/lockfile.zh-CN.md)、[权限模型](../permissions/README.zh-CN.md)、[诊断规范](../diagnostics/README.zh-CN.md)、[错误码注册表](../diagnostics/codes.zh-CN.md)、[门禁规范](../gates/README.zh-CN.md)。

## 3. 接口契约

本章是本文的接口契约。每个小节对应一条编号条款 `REQ-CFG-NN`，条款编号与英文版逐一对应；小节内的表格、代码块与规则列表同属该条款。

### 3.1 目标标识与目标描述（REQ-CFG-10，原 §1）

- 每个编译目标由一个**目标三元组**（`<arch>-<vendor>-<os>-<abi>` 形式）与一份机器可读的**目标描述**唯一确定。目标三元组是 Tier 矩阵（`docs/targets/`）的索引键；目标描述由自研工具链随版本分发，包含：架构、位宽、端序、ABI、操作系统族、指针宽度、可用目标特性、默认布局参数、支持的目标与执行环境。
- 完整的目标三元组示例：`x86_64-unknown-linux-gnu`、`aarch64-apple-darwin`、`x86_64-pc-windows-msvc`、`riscv64gc-unknown-none-elf`、`thumbv7em-none-eabihf`（裸机）。
- **目标特性**（target feature）是目标描述声明的布尔能力集合，命名空间化：

| 特性族 | 含义 |
|---|---|
| `threads` | 存在操作系统线程支持 |
| `atomic.8`、`atomic.16`、`atomic.32`、`atomic.64`、`atomic.128`、`atomic.fence` | 对应宽度原子指令与栅栏 |
| `float.f16`、`float.f32`、`float.f64`、`float.f128` | 硬件或随工具链启用的软件浮点支持 |
| `simd.64`、`simd.128`、`simd.256`、`simd.512` | 定宽 SIMD 可用性（只影响代码生成，不改变语义，见 [09-numerics-strings.md](09-numerics-strings.zh-CN.md) §4） |
| `unwind` | 目标支持非局部展开运行时 |
| `alloc`、`std` | 目标具有自研全局分配器与完整标准库平台层 |
| `os`、`bare_metal`、`uefi` 等 | 系统能力标志 |

- 目标描述具有内容摘要（哈希）；目标描述哈希进入所有缓存键与构建来源证明。编译器**不得**用宿主特性替代目标特性（交叉编译时目标与宿主不同）。

```li
/* 中文：目标查询示例（非规范）：target::has("float.f128") 与 @cfg(target_has("float.f128")) 使用相同查询结果。 */
/* English: Target query example (non-normative): target::has("float.f128") and @cfg(target_has("float.f128")) use the same query result. */
```

上述代码块仅示意查询形式；实际 `target::*` 查询见 §2。

### 3.2 构建配置与谓词（REQ-CFG-11，原 §2）

- 条件编译谓词（CFG 谓词）只读取**显式构建配置**，包括：选定目标三元组与目标描述、包特性集合（`li.toml` 的 `[features]`）、构建档位与显式选项。**不得**隐式读取宿主环境变量、主机名、时间、随机数或网络。
- 谓词语法（在 `@cfg(...)` 与 `@cfg_attr(...)` 内）：

| 谓词形式 | 语义 | 错误行为 |
|---|---|---|
| `all(p1, p2, ...)` | 全部为真；空 `all()` 为真 | 语法错误或未知谓词为 `LI-CFG-0001` |
| `any(p1, p2, ...)` | 任一为真；空 `any()` 为假 | 语法错误或未知谓词为 `LI-CFG-0001` |
| `not(p)` | 逻辑非 | 语法错误或未知谓词为 `LI-CFG-0001` |
| `feature = "name"` | 包特性已启用；`name` **必须**在清单中声明（或为隐式可选依赖特性） | 未声明为 `LI-CFG-0002` |
| `target_os`、`target_arch`、`target_family`、`target_env`、`target_vendor`、`target_abi` 的 `= "..."` 形式 | 与目标描述精确匹配 | 参数类型错误为 `LI-CFG-0001` |
| `target_endian = "little" \| "big"` | 目标端序 | 参数类型错误为 `LI-CFG-0001` |
| `target_pointer_width = "16" \| "32" \| "64" \| "128"` | 目标指针宽度 | 参数类型错误为 `LI-CFG-0001` |
| `target_has("feature.name")` | 目标特性存在 | 未知特性名为 `LI-CFG-0001` |
| `panic = "abort" \| "unwind"` | 当前构建档位的 panic 策略 | 参数类型错误为 `LI-CFG-0001` |
| `unwind = "true" \| "false"` | 当前构建档位的展开策略 | 参数类型错误为 `LI-CFG-0001` |
| `profile = "debug" \| "release" \| "aggressive"` | 构建档位 | 参数类型错误为 `LI-CFG-0001` |
| `test = "true" \| "false"` | 测试构建 | 参数类型错误为 `LI-CFG-0001` |
| `proc_macro = "true" \| "false"` | 当前目标是否编译为过程宏包 | 参数类型错误为 `LI-CFG-0001` |

- 谓词短路求值结果**必须**确定；同一配置输入在任何机器、任何时间产生相同结果。未知谓词、错误参数类型、语法错误是 `LI-CFG-0001`。
- `target::has("name")` 是 `target` 内建模块的常量函数或常量表达式，返回与 `@cfg(target_has("name"))` 相同的值；`target::os()`、`target::arch()`、`target::endian()`、`target::pointer_width()`、`target::features()` 返回编译期常量描述，供运行时代码与泛型约束使用。未知特性名同样报 `LI-CFG-0001`。

```li
@cfg(all(target_os = "linux", feature = "std"))
fn linux_std_init() { }

@cfg(any(target_arch = "x86_64", target_arch = "aarch64"))
fn desktop_entry() { }

@cfg(not(target_has("float.f128")))
fn fallback_math() { }
```

上例仅展示谓词组合形式；谓词只能读取 §2 列出的显式构建配置。

### 3.3 `@cfg` 与 `@cfg_attr`（REQ-CFG-12，原 §3）

- `@cfg(pred)` 可出现在项、语句与匹配臂（[02-grammar.md](02-grammar.zh-CN.md) §8）。求值为真时保留并参与解析后的名字解析、类型检查与代码生成；为假时该节点被**删除**，其内部不参与名字解析、类型检查、借用检查与代码生成。
- 被删除的节点**必须**仍然通过词法与语法分析；词法或语法错误不因 `@cfg` 为假而忽略。语义错误（未解析名字、类型错误、借用错误）在删除的节点内不报告。
- `@cfg_attr(pred, attr)` 在 `pred` 为真时等价于写出 `attr`，为假时为空。`attr` **必须**是合法的内建属性；`@cfg_attr` 可嵌套且可生成 `@cfg`，按从外到内展开。**不得**用它生成过程宏属性。
- 同一节点上的多个 `@cfg` 按逻辑与组合；`@cfg` 与宏展开的顺序：先展开声明式宏产生节点，再对节点求值 `@cfg` 与 `@cfg_attr`；被 `@cfg` 删除的宏调用不展开。
- `@cfg` 作用于 `use` 项时，导入随项一起删除；作用于语句时，删除后所在块结构仍须合法；作用于匹配臂时，剩余臂须重新通过穷尽性检查。
- 条件编译**不得**改变文法、关键字或记号含义；**不是**文本预处理器：不支持宏式 token 替换或包含指令。跨平台代码应使用 `@cfg` 在项、语句、匹配臂粒度切换。

```li
@cfg(feature = "std")
use std::io::File;

@cfg_attr(feature = "std", inline)
fn helper() { }
```

上例仅展示 `@cfg` 与 `@cfg_attr` 的写法；`@cfg` 为假时节点仍须通过词法与语法分析，但不参与语义检查。

### 3.4 包特性（REQ-CFG-13，原 §4）

- 包特性在 `li.toml` 的 `[features]` 中声明；每个特性是布尔开关，默认禁用，`default` 特性可由包声明并默认启用。特性是**加性**的：启用一个特性**不得**要求禁用另一个特性（禁止负特性）。
- 依赖可指定启用的特性（`features = [...]`）；特性统一（unification）在解析后的依赖图上进行。同一包在不同构建目标下可以有不同的特性集合；每个目标解析出的精确特性集合进入锁文件、构建来源证明与缓存键。
- 可选依赖隐式产生同名特性；`dep:name` 语法可禁用隐式特性（具体清单语法见 [li.toml 规范](../manifest/li-toml.zh-CN.md)）。
- 未声明的特性被启用是 `LI-CFG-0002`；标准库保留特性名（`core`、`alloc`、`std`、`exceptions`、`gc`、`proc-macro` 等）由标准库规范声明，用户包**不得**重新定义保留名（`LI-CFG-0003`）。
- 特性切换可以改变导出符号、布局与行为；发布包的外部接口描述**必须**记录接口所需的特性与 `@cfg` 条件，链接时按解析后的特性集合选择匹配的接口描述（见 [08-ffi.md](08-ffi.zh-CN.md) §6）。

```toml
[features]
default = ["std"]
std = []
simd = ["dep:simd-backend"]
```

上例仅示意 `[features]` 语法；保留名与未声明特性的错误见 §6。

### 3.5 缓存与可复现性（REQ-CFG-14，原 §5）

- 查询缓存键**必须**包含：

| 输入类别 | 必含内容 |
|---|---|
| 源与依赖 | 编译单元源文件内容哈希；依赖包源 ID、版本与特性集合 |
| 目标 | 目标三元组、目标描述哈希、目标特性集合 |
| 条件与选项 | 当前 `@cfg` 求值结果；构建档位；影响语义的选项 |
| 工具链与模式 | 编译器版本与协议版本；`--test` 与 `--proc-macro` 标志 |

- 任何未进入缓存键的构建输入都是缺陷；编译器**不得**缓存跨配置不兼容的查询结果。
- 给定相同的源、依赖、目标描述、特性集合与选项，编译结果**必须**逐字节可复现（时间戳、路径、主机信息不得写入产物，除非显式调试选项且不在发布产物中）。
- 并行编译与增量编译**不得**改变 `@cfg` 求值结果；目标配置在单个编译单元内不可变。

## 4. 流程

本章描述使用本规格的操作流程，不新增语义规则。

1. 读取目标描述与清单声明的包特性。
2. 求值 `@cfg` 与 `@cfg_attr` 谓词。
3. 裁剪不满足条件的项并检查剩余代码。
4. 计算并校验缓存键的确定性。

- **REQ-CFG-40**：实现**必须**按上述流程顺序执行本规格；任一步失败不得产出被验收的构建产物。

## 5. 错误码

- **ERR-CFG-01**：本文列出的错误行为**必须**以 §5 所示或[错误码注册表](../diagnostics/codes.zh-CN.md)登记的稳定错误码报告；未登记错误码不得出现在发布构建中。

### 5.1 错误（ERR-CFG-01，原 §6）

| 错误码 | 触发条件 | 诊断要求 |
|---|---|---|
| `LI-CFG-0001` | 谓词语法错误、未知谓词、错误参数类型或未知目标特性 | 指向谓词位置；在可得时建议可用目标特性或特性名 |
| `LI-CFG-0002` | 启用或引用未声明的包特性 | 指向谓词位置；在可得时建议可用特性名 |
| `LI-CFG-0003` | 用户包重定义保留特性名 | 指向清单中的保留名定义 |
| `LI-CFG-0004` | 目标三元组不存在，或目标描述缺失或摘要不匹配 | 指向目标三元组或目标描述引用 |

错误**必须**指向谓词位置并提供可用目标特性或特性名建议（若可得）。

## 6. 权限

本模块不定义运行时能力，也不新增权限种类。

目标查询与 `@cfg` 只读取编译器内置目标描述和清单声明，不授予构建期文件或网络访问。

- **REQ-CFG-60**：本文条款不得被解释为授予文件、网络、进程或环境变量访问权限；权限授予、声明与强制以[权限模型](../permissions/README.zh-CN.md)为准。

## 7. 量化指标

| 指标 | 目标 | 测量方法 | 样本量 | 口径 | 回退条件 |
|---|---|---|---|---|---|
| 成对条款与标题 | 中英条款 ID 集合相等，标题深度序列一致 | 运行 §9 中的检查脚本 | 全量文档 | 精确计数，缺失即失败 | 任一不一致即门禁失败 |
| 错误码引用 | 正文引用的错误码均在注册表登记 | 运行 §9 中的检查脚本 | 全量错误码 | 精确计数 | 存在未登记码即门禁失败 |
| 性能阈值 | 本文不设数值性能阈值 | 由[基准规范](../benchmarks/README.zh-CN.md)的 `BENCH-*` 条款给出 | 按基准规范 | 按基准规范 | 未实测不得声称通过 |

- **BENCH-CFG-01**：本文条款数 10 条、契约小节 5 节，中英两侧数量**必须**相等；测量方法为 §9 的脚本计数，样本为全量文档，回退条件为计数不等即失败。

## 8. 兼容版本

- 本文档冻结于 M0（`spec_version: 0.1.0`，状态 `frozen`）；语义变更只能由新 edition 引入，并至少提前一个 edition 给出废弃警告。
- 错误码与错误行为在 1.0.0 前保持稳定；新增或改变错误码**必须**更新[错误码注册表](../diagnostics/codes.zh-CN.md)并保持中英成对。
- **REQ-CFG-80**：版本变化**必须**按[门禁规范](../gates/README.zh-CN.md)记录证据；未在目标矩阵声明的目标不得被声称为已支持。

## 9. 验收用例

| 用例 | 类型 | 测试 | 通过标准 |
|---|---|---|---|
| AC-CFG-01 | 自动化脚本 | 运行本节检查脚本比较中英两侧条款 ID、验收用例 ID 与标题深度序列 | 输出 `ok=True` |
| AC-CFG-02 | 明确测试项 | `@cfg` 真值表与缓存键确定性用例覆盖 §2–§5 | 用例全部通过，无未预期失败 |
| AC-CFG-03 | 自动化脚本 | 检查正文所有错误码均在注册表登记 | 未登记错误码 0 个 |

### 9.1 验证关注点

以下为从规范性条款导出的可测试检查项，属于验证建议，不新增要求；门禁要求以 [门禁规范](../gates/README.zh-CN.md) 为准。

| 验证领域 | 依据条款 | 验证方式（建议） |
|---|---|---|
| 目标描述与摘要 | §1 | 核对目标描述字段与内容摘要；验证摘要进入缓存键与构建来源证明；交叉编译时宿主特性不替代目标特性。 |
| 目标特性命名空间 | §1 | 检查 `threads`、`atomic.*`、`float.*`、`simd.*`、`unwind`、`alloc`/`std` 与系统能力标志的查询结果。 |
| 谓词语义与确定性 | §2 | 测试空 `all()` 为真、空 `any()` 为假、`not`、短路、未知谓词与未知目标特性命中 `LI-CFG-0001`、确定性结果。 |
| `target::*` 查询 | §2 | 比较 `target::has("name")` 与 `@cfg(target_has("name"))` 的结果；测试未知特性名 `LI-CFG-0001`。 |
| `@cfg` 删除语义 | §3 | 验证被删除节点仍通过词法与语法分析、不报告语义错误、不展开宏调用；验证匹配臂重新穷尽性检查。 |
| `@cfg_attr` | §3 | 测试嵌套、生成 `@cfg`、从外到内展开；非法内建属性与过程宏属性生成被拒绝。 |
| 包特性 | §4 | 验证加性规则、依赖统一、可选依赖隐式特性与 `dep:name`、未声明特性 `LI-CFG-0002`、保留名冲突 `LI-CFG-0003`。 |
| 缓存与可复现性 | §5 | 核对缓存键全部必含输入；重复构建逐字节比较；并行与增量构建比较 `@cfg` 结果；目标配置不可变。 |
| 错误与诊断 | §6 | 对四类 `LI-CFG-*` 断言错误位置与可行建议。 |

### 9.2 验收检查脚本

```sh
python3 - <<'PY'
import re, sys
en = open('docs/language/11-conditional-compilation.en.md', encoding='utf-8').read()
zh = open('docs/language/11-conditional-compilation.zh-CN.md', encoding='utf-8').read()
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
rc = 'REQ-CFG'
ac = 'AC-CFG'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 10
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
