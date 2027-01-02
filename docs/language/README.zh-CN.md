---
title: li 语言规格总览
document_id: LI-SPEC-LANG-000
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: zh-CN
---

# li 语言规格总览

简体中文 | [English](README.md)

## 1. 目的与非目标

本目录是 li 语言 0.1.0（M0 冻结）的规范性规格。它定义语言的语义契约；完整实现只在 M10 要求，各里程碑按 `docs/gates/` 的出口门禁逐步覆盖。

本文档（`LI-SPEC-LANG-000`）是语言规格的总览与索引，说明设计目标、非目标、版本与一致性模型、文档地图、安全模型和示例约定，并给出各语言规格之间的阅读关系。本文档在 M0 冻结，与语言规格 `01`–`11` 及仓库其他规范共同构成 li 0.1.0 的规范基线。

- **语言使用者与包作者**：先读 §1–§3、§6–§7，再按需查阅 `01`–`11` 对应主题。
- **编译器与工具链实现者**：按 `01` → `11` 顺序阅读；交叉引用以各文档条款号为准，迁移与增量实现以 [门禁规范](../gates/README.zh-CN.md) 为准。
- **语言设计与评审者**：读 §1–§4、§6 与 [术语表](../glossary/README.zh-CN.md)、[双语规范](../bilingual/README.zh-CN.md)。
- **领域库与生态作者**：在语言规格之外读 [全领域覆盖矩阵](../domains/README.zh-CN.md)、[Tier 矩阵](../targets/README.zh-CN.md)、[清单规范](../manifest/README.zh-CN.md) 与 [权限模型](../permissions/README.zh-CN.md)。

- **REQ-LANG-01**：本文的规范性要求是 §3–§8 中带 `REQ-`、`ERR-`、`BENCH-` 编号的条目；示例与“说明（非规范）”不构成额外要求。
- **REQ-LANG-02**：本文不得被解释为授予超出 §6 所列的权限；与其他规范冲突时按[术语表](../glossary/README.zh-CN.md) §2.2 的归属划分处理。

## 2. 术语引用

### 2.1 规范用语与术语

- 本目录及各语言文档中的 **必须 / 不得 / 应该 / 可以** 按 `AGENTS.md` R9 的 RFC 2119 用语解释；规范冲突的优先级与文档维护规则见 [规范总索引](../README.zh-CN.md)。
- 语言版本以数字编号的条目（`01`–`11`）组织；每条语言条款均附稳定错误码，错误码注册表见 [错误码注册表](../diagnostics/codes.zh-CN.md)。
- 规范正文中的“必须”类条款是正式要求；非规范说明、示例与建议不构成额外要求。

| 术语 | English | 含义 |
|---|---|---|
| 安全区 | safe region | 通过所有权、借用、类型与 `Send`/`Sync` 检查保证无未定义行为的默认语言子集。 |
| 未定义行为 | undefined behavior (UB) | 只允许在 `unsafe` 中由违反安全契约引起的现象；安全区不得产生。 |
| 全量双语 | full bilingualism | 中英关键字、API、错误、文档与工具输出一一对等；混写合法并共享同一 AST/IR。 |
| 版本世代 | edition | 隔离破坏性语法或语义变更的版本通道；同一 edition 内稳定语义不变。 |
| 单态化 | monomorphization | 为每个具体泛型实参组合生成专用代码的实现方式。 |
| 一致性 | coherence | 防止 trait 实现冲突的规则集合。 |
| 目标特性 | target feature | 目标描述声明的布尔能力，通过条件编译查询。 |
| 入口 | entry | 由 `@entry(kind)` 标注的根模块自由函数。 |
| 构建来源证明 | build provenance | 记录源码、工具链、选项、权限授予与结果哈希的可验证记录。 |

### 2.2 相关规范

- [双语规范](../bilingual/README.zh-CN.md)：中英拼写、AST/IR 共享与文档注释规则。
- [术语表](../glossary/README.zh-CN.md)：规范术语的权威定义。
- [全领域覆盖矩阵](../domains/README.zh-CN.md)、[Tier 矩阵](../targets/README.zh-CN.md)、[基准规范](../benchmarks/README.zh-CN.md)。
- [诊断规范](../diagnostics/README.zh-CN.md)、[错误码注册表](../diagnostics/codes.zh-CN.md)。
- [清单与锁文件规范](../manifest/README.zh-CN.md)、[权限模型](../permissions/README.zh-CN.md)。
- [链接器规范](../linker/README.zh-CN.md)、[门禁规范](../gates/README.zh-CN.md)、[规范总索引](../README.zh-CN.md)。

## 3. 接口契约

本章是本文的接口契约。每个小节对应一条编号条款 `REQ-LANG-NN`，条款编号与英文版逐一对应；小节内的表格、代码块与规则列表同属该条款。

### 3.1 设计目标（REQ-LANG-10，原 §1）

1. **一个语言，全部领域**：系统、远程、CLI、服务器、Web、嵌入式、实时、科学计算、AI、脚本、DSL、自动化使用同一语法、同一类型系统、同一 AST/IR。
2. **默认安全**：安全区无未定义行为；所有权与借用检查零开销；未定义行为只允许出现在 `unsafe` 中。
3. **原生性能**：默认单态化、零运行时、静态自包含原生二进制；不隐式装箱、不隐式 RC/GC。
4. **显式优先**：会改变语义的选择（溢出、分配失败、内存模式、动态分发、布局、ABI、展开、fast-math、跨包内联）**必须**显式标注并可审计。
5. **全量双语**：中英关键字、API、错误、文档、工具输出一一对等；混写合法；共享同一 AST/IR（见 [双语规范](../bilingual/README.zh-CN.md)）。
6. **可验证**：每条规范可被测试、审计或评审；诊断带稳定错误码。

### 3.2 非目标（0.1.0 版本范围）（REQ-LANG-11，原 §2）

- 不兼容任意 C/C++ 源码；跨语言只承诺 C ABI 互操作与显式绑定生成。
- 不提供文本预处理器；不设隐式全局构造器；不提供隐式数值转换。
- 不内置中心包仓库；不把领域库塞进 `std`。
- 不承诺默认内存布局稳定；稳定布局只在 `repr(C)` / `repr(li-stable)` 边界上承诺。
- 过程宏是显式可选的沙箱层，不是核心编译路径的一部分。

### 3.3 方言与版本（REQ-LANG-12，原 §3）

- 语言版本以 edition 标识（如 `2027`）；同一 edition 内稳定语义不变。破坏性变更只能由新 edition 引入，且至少提前一个 edition 给出废弃警告。
- `spec_version: 0.1.0` 对应 M0 规范冻结；里程碑与版本号映射：M0=0.1.0，M1=0.2.0，…，M9=0.10.0，M10=1.0.0。

### 3.4 一致性模型（REQ-LANG-13，原 §4）

| 类别 | 含义 |
|---|---|
| 必须满足（well-defined） | 规范规定唯一结果，或规定可观察结果集合且程序不得依赖集合之外的内容。 |
| 实现定义（implementation-defined） | 实现必须选择一种行为并记录在目标描述与文档中；程序可查询。 |
| 未指定（unspecified） | 多种合法结果之一，程序不得依赖具体选择（如求值顺序中的副作用顺序，见 §4.1）。 |
| 未定义行为（UB） | 只允许在 `unsafe` 内由违反 `unsafe` 契约引起；安全区不得产生 UB。 |

#### §4.1 求值顺序

- 函数实参、数组元素、元组元素、结构体字面量字段的求值顺序在 0.1.0 中为**未指定**；操作数中的副作用不得被依赖。
- 调用接收者、方法调用的实参求值先于调用；`&&`、`||`、`?`、`if`、`match` 按语义短路或分支。
- 赋值右侧先于左侧地址求值。复合赋值 `a op= b` 的左侧地址只求值一次。
- 编译器**可以**并行求值互不依赖的纯表达式；有副作用的表达式按程序顺序保持可观察效果（当顺序被规范规定时）。

#### §4.2 目标特性

核心语言不要求堆、操作系统、线程、浮点或原子。依赖这些特性的语言构造（`async`、原子、浮点字面量）按目标特性可用性检查，或以显式编译错误拒绝。可查询的目标特性见 [11-conditional-compilation.md](11-conditional-compilation.zh-CN.md)。

### 3.5 文档地图（REQ-LANG-14，原 §5）

| 编号 | 文档 | 内容 |
|---|---|---|
| 01 | [词法](01-lexical.zh-CN.md) | 源编码、注释、标识符、关键字、字面量、属性、记号 |
| 02 | [语法](02-grammar.zh-CN.md) | 文法、项、语句、表达式、模式、优先级、属性位置 |
| 03 | [类型](03-types.zh-CN.md) | 原始、复合与名义类型、泛型参数、强制转换、推断、变型、DST、对象安全 |
| 04 | [内存](04-memory.zh-CN.md) | 所有权、借用、生命周期、析构、内部可变性、可选内存模式、unsafe 边界 |
| 05 | [并发](05-concurrency.zh-CN.md) | Send/Sync、线程、原子与内存顺序、async 所有权、panic 传播 |
| 06 | [错误](06-errors.zh-CN.md) | Option/Result、`?`、panic、展开、分配失败、局部异常 |
| 07 | [泛型与元编程](07-generics-traits-macros.zh-CN.md) | 单态化、trait、一致性、宏、过程宏、编译期求值 |
| 08 | [FFI 与 ABI](08-ffi.zh-CN.md) | C ABI、布局、符号修饰、外部接口描述、内联汇编、动态链接 |
| 09 | [数值与文本](09-numerics-strings.zh-CN.md) | 整数溢出、IEEE 754、定点、Decimal、复数、SIMD、字符串、反射、序列化 |
| 10 | [模块与入口](10-modules-entry.zh-CN.md) | 包内模块、可见性、路径、入口种类、模块初始化 |
| 11 | [目标配置与条件编译](11-conditional-compilation.zh-CN.md) | 结构化目标查询、`@cfg`、特性开关、缓存键 |

相关规范：双语 [双语规范](../bilingual/README.zh-CN.md)、诊断 [诊断规范](../diagnostics/README.zh-CN.md)、清单 [清单规范](../manifest/README.zh-CN.md)、权限 [权限模型](../permissions/README.zh-CN.md)、门禁 [门禁规范](../gates/README.zh-CN.md)、术语 [术语表](../glossary/README.zh-CN.md)。

### 3.6 安全模型概览（REQ-LANG-15，原 §6）

- **安全区**：默认代码。编译器通过所有权、借用、生命周期、类型、`Send`/`Sync` 与边界检查保证无 UB。
- **`unsafe`**：块或函数上的显式标注；只放宽相应检查（解引用裸指针、调用 `unsafe fn`、访问 `static mut`、读写联合体字段、内联汇编、`unsafe impl`），不关闭所有权语义。
- **契约责任**：`unsafe` 的使用**必须**满足被调用方文档给出的安全契约；违反契约即构成 UB。
- **可审计**：编译器按包统计 `unsafe` 块或函数的数量、位置与原因分类，输出到审计报告并写入构建来源证明（`li audit unsafe`）。
- **FFI、汇编与编译器内建**是安全区之外的显式边界；边界类型、布局与符号规则见 [08-ffi.md](08-ffi.zh-CN.md)。

### 3.7 示例约定（REQ-LANG-16，原 §7）

规范中的示例默认使用英文拼写；[双语规范](../bilingual/README.zh-CN.md) 给出等价中文拼写。示例只说明语义，不构成额外要求。示例中的 `std::` 路径指标准库，未在 M0 冻结具体 API；相应 API 在对应里程碑的规范中冻结。

## 4. 流程

本章描述使用本规格的操作流程，不新增语义规则。

1. 使用者先读 §1–§4 与 §6–§7，再按 §5 的文档地图进入 01–11。
2. 实现者按 01 → 11 的顺序实现，并以[门禁规范](../gates/README.zh-CN.md)确认覆盖。
3. 评审者核对 §2 的术语与 §4 的一致性原则。

- **REQ-LANG-40**：实现**必须**按上述流程顺序执行本规格；任一步失败不得产出被验收的构建产物。

## 5. 错误码

- **ERR-LANG-01**：本文列出的错误行为**必须**以 §5 所示或[错误码注册表](../diagnostics/codes.zh-CN.md)登记的稳定错误码报告；未登记错误码不得出现在发布构建中。

本文不引入独立错误码。下列是 §3 引用的错误码，全部登记在[错误码注册表](../diagnostics/codes.zh-CN.md)，含义以该表为准：

（无）

## 6. 权限

本模块不定义运行时能力，也不新增权限种类。

- **REQ-LANG-60**：本文条款不得被解释为授予文件、网络、进程或环境变量访问权限；权限授予、声明与强制以[权限模型](../permissions/README.zh-CN.md)为准。

## 7. 量化指标

| 指标 | 目标 | 测量方法 | 样本量 | 口径 | 回退条件 |
|---|---|---|---|---|---|
| 成对条款与标题 | 中英条款 ID 集合相等，标题深度序列一致 | 运行 §9 中的检查脚本 | 全量文档 | 精确计数，缺失即失败 | 任一不一致即门禁失败 |
| 错误码引用 | 正文引用的错误码均在注册表登记 | 运行 §9 中的检查脚本 | 全量错误码 | 精确计数 | 存在未登记码即门禁失败 |
| 性能阈值 | 本文不设数值性能阈值 | 由[基准规范](../benchmarks/README.zh-CN.md)的 `BENCH-*` 条款给出 | 按基准规范 | 按基准规范 | 未实测不得声称通过 |

- **BENCH-LANG-01**：本文条款数 12 条、契约小节 7 节，中英两侧数量**必须**相等；测量方法为 §9 的脚本计数，样本为全量文档，回退条件为计数不等即失败。

## 8. 兼容版本

- 本文档冻结于 M0（`spec_version: 0.1.0`，状态 `frozen`）；语义变更只能由新 edition 引入，并至少提前一个 edition 给出废弃警告。
- 错误码与错误行为在 1.0.0 前保持稳定；新增或改变错误码**必须**更新[错误码注册表](../diagnostics/codes.zh-CN.md)并保持中英成对。
- **REQ-LANG-80**：版本变化**必须**按[门禁规范](../gates/README.zh-CN.md)记录证据；未在目标矩阵声明的目标不得被声称为已支持。

## 9. 验收用例

| 用例 | 类型 | 测试 | 通过标准 |
|---|---|---|---|
| AC-LANG-01 | 自动化脚本 | 运行本节检查脚本比较中英两侧条款 ID、验收用例 ID 与标题深度序列 | 输出 `ok=True` |
| AC-LANG-02 | 明确测试项 | 01–11 各文档均可解析、成对且无死链，文档地图中的路径全部指向存在的文件 | 用例全部通过，无未预期失败 |
| AC-LANG-03 | 自动化脚本 | 检查正文所有错误码均在注册表登记 | 未登记错误码 0 个 |

### 9.1 验证关注点

本章为维护与验收摘要，不新增要求；正式规则见 `AGENTS.md` 与 [门禁规范](../gates/README.zh-CN.md)。

- 语言版本的 edition 与里程碑映射保持 §3 的约定；规范变更须保持中英文树相对路径一致、逐条语义对等与链接有效。
- 按 [门禁规范](../gates/README.zh-CN.md)：M0 检查语言规格 `01`–`11` 与相关规范齐备、跨语言树相对路径与语义对等、内部 Markdown 链接有效、正文引用的稳定错误码存在于 [错误码注册表](../diagnostics/codes.zh-CN.md)、正文无禁用措辞；M10 检查全部受影响规范文档双语同步、链接有效与无禁止措辞。
- 规范条款的可验收性通过测试、审计或评审体现；实现进度与验收证据以 [门禁规范](../gates/README.zh-CN.md) 为准，未实际运行的检查不得声称通过（`AGENTS.md` R7）。

### 9.2 验收检查脚本

```sh
python3 - <<'PY'
import re, sys
en = open('docs/language/README.md', encoding='utf-8').read()
zh = open('docs/language/README.zh-CN.md', encoding='utf-8').read()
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
rc = 'REQ-LANG'
ac = 'AC-LANG'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 12
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
