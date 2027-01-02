---
title: 错误处理、panic 与分配失败
document_id: LI-SPEC-LANG-060
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: zh-CN
---

# 06 错误处理、panic 与分配失败

简体中文 | [English](06-errors.en.md)

## 1. 目的与非目标

本文规定 li 的错误处理模型：默认以 `Option`/`Result` 与 `?` 进行可恢复错误的返回值传播；`panic` 作为不变量破坏的受控失败及其 `abort`/`unwind` 策略；显式可选的局部异常（`exception`/`throws`/`throw`/`try`/`catch`）及其启用条件；分配失败策略与可失败分配 API；以及稳定错误码与诊断约定。

- **范围**：`Option`/`Result` 与 `?` 的类型约束和诊断、panic 负载与策略、`catch_unwind` 与边界规则、局部异常的声明/签名/抛出/捕获与展开安全、分配失败行为、错误码类别与跨版本稳定性。
- **非目标**：标准库错误类型的完整 API 列表与消息目录格式（由标准库/诊断规范冻结）、具体展开运行时或回溯符号化算法（只规定行为与自研要求）、栈展开的字节级实现（见后端规范）、`std` 之外错误类型的设计指南。

本文面向编译器语义检查与代码生成实现者、运行时与标准库开发者、FFI 绑定生成器作者、脚本/应用层语言用户、规范评审者。§1–§5 为规范条款；摘要、范围、读者指南、术语表、标注为“说明（非规范）”的块及末尾验证与关系说明均为非规范内容。链式与错误传播示例使用英文拼写，仅说明语义。

- **REQ-ERR-01**：本文的规范性要求是 §3–§8 中带 `REQ-`、`ERR-`、`BENCH-` 编号的条目；示例与“说明（非规范）”不构成额外要求。
- **REQ-ERR-02**：本文不得被解释为授予超出 §6 所列的权限；与其他规范冲突时按[术语表](../glossary/README.zh-CN.md) §2.2 的归属划分处理。

## 2. 术语引用

### 2.1 规范用语与术语

本文使用 `AGENTS.md` R9 的 RFC 2119 风格用语。术语以 `docs/glossary/` 为准；首次出现给出另一语言。本文关键术语：

| 中文 | English | 含义 |
|---|---|---|
| 可恢复错误 | recoverable error | 调用方可以通过返回值或显式控制流处理的错误 |
| 终止 | panic | 检测到不可继续的不变量破坏时的受控失败；默认 `panic=abort` |
| 展开 | unwinding | panic 或异常沿调用栈传播并运行析构的机制；默认关闭，显式启用 |
| 局部异常 | local exception | 显式可选、类型化的局部错误传播机制，仅在启用 `exceptions` 特性时可用 |
| 分配失败 | allocation failure | 分配器无法满足分配请求的状态；分为不可失败与可失败 API 路径 |

> **说明（非规范）**：本文中的“局部”指异常只在启用了特性且声明了 `throws` 的函数之间按类型传播，而不是跨进程或跨 FFI 边界的通用异常机制；panic 与局部异常共享展开运行时但语义分离。

### 2.2 相关规范

| 规范 | 关系 |
|---|---|
| [02 语法与文法](02-grammar.zh-CN.md) | 定义 `throws`、`throw`、`try`/`catch`、`exception` 的文法 |
| [03 类型系统](03-types.zh-CN.md) | 定义 `Result`/`Option`、错误类型与 `From` 约束 |
| [04 所有权、借用与内存模型](04-memory.zh-CN.md) | 定义析构、`Drop`、`unsafe` 与分配器策略 |
| [05 并发与原子](05-concurrency.zh-CN.md) | 定义任务边界 panic 传播与执行器关系 |
| [08 FFI 与 ABI](08-ffi.zh-CN.md) | 定义 FFI 边界展开规则与 `@abort_on_unwind` |
| [09 数值与文本](09-numerics-strings.zh-CN.md) | 定义整数溢出/除零等 panic 触发条件 |
| [10 模块与入口](10-modules-entry.zh-CN.md) | 定义入口 `main` 可声明 `throws` 与未捕获异常退出行为 |
| [诊断码注册表](../diagnostics/codes.zh-CN.md) | 定义 `LI-ERR-*`、`LI-PANIC-*`、`LI-MEM-*`、`LI-FFI-*`、`LI-TARGET-*`、`LI-LINT-*` 错误码 |
| [出口门禁](../gates/README.zh-CN.md) | 规定各里程碑的错误处理与最低设备验收要求 |
| [术语表](../glossary/README.zh-CN.md) | 本文术语的权威定义 |

## 3. 接口契约

本章是本文的接口契约。每个小节对应一条编号条款 `REQ-ERR-NN`，条款编号与英文版逐一对应；小节内的表格、代码块与规则列表同属该条款。

### 3.1 默认模型：`Option`、`Result` 与 `?`（REQ-ERR-10，原 §1）

- `Option<T>`（`Some(T)` / `None`）与 `Result<T, E>`（`Ok(T)` / `Err(E)`）定义于 `core`，不依赖堆或运行时。全部可恢复错误默认通过返回值传播，零开销。
- `?` 后缀运算符：
  - 作用于 `Result<T, E>`：`Err(e)` 时提前返回 `Err(From::from(e))`；因此外层函数返回类型必须是 `Result<_, F>` 且 `F: From<E>`。
  - 作用于 `Option<T>`：`None` 时提前返回 `None`；外层返回类型必须是 `Option<_>`。
  - 两种用途不得在同一函数返回类型上混用；混合需要显式转换（`ok_or`、`ok_or_else` 等）。
- 表达式位置上的 `Result`/`Option` 值被丢弃时触发 `LI-LINT-0003`（默认警告，`@deny(unused_must_use)` 可升级为错误）。`?` 之外的隐式错误传播不存在：没有隐式异常、没有隐式 `From` 转换。
- 错误类型**应该**在 `std` 中实现 `Error` trait 并提供稳定诊断信息；跨库错误通过显式 `From` 实现转换。

> **说明（非规范）**：`?` 在 `Result` 上的转换通过 `From::from(e)` 显式可见于类型约束；`Option` 分支不执行 `From` 转换，因此两种用途不能仅靠外层返回类型自动统一。

### 3.2 `panic`（REQ-ERR-11，原 §2）

- **触发方式**：`panic!` 宏（标准库，提供中英文名）；标准库在运行时检查失败时触发（整数溢出/除零按 `09-numerics-strings`、越界索引、`unwrap()` 于 `None`/`Err`、`RefCell` 借用冲突、`unreachable!`、失效的 `let else` 等）。
- **panic 负载**：稳定 panic 码（`LI-PANIC-*`）加类型化负载（`&'static str`、格式化消息或 `Box<dyn Any + Send>`）。稳定码必须始终可获取；人类可读文本由双语消息目录按当前语言选择，测试与工具**不得**依赖本地化文本，只依赖稳定码与结构化数据。
- **默认策略 `panic=abort`**：不链接任何展开运行时；触发 panic 时先向标准错误写出诊断（稳定码 + 本地化文本 + 位置，能力允许时），然后中止进程（或陷入目标定义的 trap）。**不**运行析构函数。核心语言与最小运行时中不存在展开表。
- **显式策略 `panic=unwind`**：必须显式写入构建档位，工具链链接自研展开运行时；栈展开时按 `04-memory` §1.2 运行析构函数；`catch_unwind` 可用；panic 钩子（`set_hook`）与回溯（`li_backtrace` 环境变量或构建选项）由标准库提供，符号化与回溯实现自研。展开期间析构函数再次 panic 导致立即中止。
- **裸机/实时**：强制 `panic=abort`；构建档位要求 `unwind=true` 的配置在该类目标上是编译错误（`LI-TARGET-0003`）。`catch_unwind` 在 `panic=abort` 下不存在。
- **`catch_unwind(f) -> Result<T, Box<dyn Any + Send>>`**：只在 `panic=unwind` 下存在；参数 `f: FnOnce() -> T + UnwindSafe`；`AssertUnwindSafe` 可显式断言。`catch_unwind` 只捕获 panic，**不**捕获局部异常；`catch` 也只捕获局部异常，**不**捕获 panic。
- **边界规则（硬性）**：panic **不得**跨 FFI 边界、任务边界、线程边界或裸机入口展开。跨 FFI 的展开是未定义行为，编译器**必须**在可判定时以编译错误拒绝：对于 `extern "C"` 等外部 ABI 的导出函数，若其函数体存在可能展开到边界的路径，且未用 `catch_unwind` 完全捕获、也未标注 `@abort_on_unwind`，则编译失败（`LI-FFI-0020`）。`@abort_on_unwind` 使边界处的中止成为已定义行为（诊断后中止）。从 li 调用外部 C/C++ 函数时，外部函数不得让异常穿过 li 栈帧；该约束属于 FFI 契约，由绑定生成器记录。
- 复盘与可观测性：panic 诊断含稳定码、位置、可选的调用回溯；`panic=abort` 下的回溯依赖自研的帧指针/展开表元数据，能力允许时输出。

> **说明（非规范）**：稳定码与本地化文本分离，使自动化测试与工具可以在不依赖语言环境的情况下断言失败原因；`panic=abort` 与 `panic=unwind` 的区别在于是否链接展开运行时及是否运行析构，而非 panic 码本身。

### 3.3 局部异常（显式可选）（REQ-ERR-12，原 §3）

局部异常用于脚本与应用层的可恢复控制流，是**显式启用**的特性，不改变默认模型。

- **启用条件**：构建档位 `unwind=true` **且**包清单启用特性 `exceptions`。在 `panic=abort`、裸机/实时或未启用该特性的包中，`exception`、`throws`、`throw`、`try`/`catch` 全部是编译错误（`LI-ERR-0001`）。
- **声明**：`exception Name : Bounds;` 声明一个零大小名义类型并自动实现内建 `Exception` trait；需要携带数据的异常用普通结构体/枚举并显式 `impl Exception for MyError {}`。`Exception` 是安全 trait（可空实现），不是 `unsafe trait`。
- **函数签名**：`fn f() throws E` 表示函数可以抛出类型 `E: Exception` 的值。`throws` 是签名的一部分，进入类型系统与查询缓存键。未声明 `throws` 的函数内不得出现可能抛出的调用（除非被 `try/catch` 完全处理）。
- **抛出与捕获**：
  - `throw e` 中 `e` 的类型必须**恰好**是当前函数的 `throws` 类型 `E`；需要换类型时显式写 `throw e.into()`。
  - `try { A } catch e: T1 { B } catch e { C }`：按书写顺序做类型定向匹配；首个匹配的类型捕获，未匹配的继续向外传播。`catch` 绑定按值取得异常；每个 `catch` 块必须与 `try` 块具有相同类型（或发散 `!`）。
  - 没有匹配的 `catch` 时，异常向外传播，因此外层函数必须声明兼容的 `throws`；`try` 表达式作为一个整体仍可能抛出。
  - 异常只能由 `throw` 显式抛出；标准库与运行时**不得**隐式抛出异常。
- **与 panic 的关系**：两者共用同一自研展开运行时与析构规则，但语义分离：panic 表示不变量破坏，不保证可恢复；异常是类型化的局部错误传播。两者互不捕获，任何一方都**不得**跨 FFI、任务或线程边界展开。
- **入口**：`main` 可以声明 `throws E`；未捕获异常到达入口时，平台适配层打印稳定诊断码并以非零退出码结束（见 `10-modules-entry`）。
- **异常安全**：展开过程中析构函数必须保持不变量（禁止在析构中再次抛出或 panic；再次抛出导致中止）。

> **说明（非规范）**：`throws` 进入查询缓存键意味着改变抛出类型会影响依赖该签名的跨包检查结果；异常类型定向匹配不发生隐式转换，类型不匹配时异常继续向外传播。

### 3.4 分配失败（REQ-ERR-13，原 §4）

- 默认策略：不可失败的分配 API 失败即中止（`LI-MEM-0001` 诊断），不展开、不返回。
- 可失败 API：`try_alloc`、`try_reserve`、`try_push` 等显式返回 `Result<_, AllocError>`；`AllocError` 实现 `Error`。可失败路径在分配失败后必须保持容器与数据结构的不变量，调用方可以继续运行或诊断。
- 构建档位可设 `alloc_error = "abort" | "panic"`；`panic` 在 `unwind=false` 时退化为中止。该设置进入锁文件与构建来源证明。裸机上禁用全局分配器时，不可失败分配 API 不存在（`LI-MEM-0020`），必须使用可失败 API、显式分配器或 arena。
- 编译器与工具链本体的分配失败必须可恢复并输出明确诊断，不直接 `abort`（见 `docs/gates/` 最低设备门禁）。

> **说明（非规范）**：分配失败有两条独立路径：不可失败 API 的失败策略由构建档位决定；可失败 API 把失败作为返回值交给调用方。保持容器与数据结构的不变量是调用方在分配失败后继续运行或诊断的前提。

## 4. 流程

本章描述使用本规格的操作流程，不新增语义规则。

1. 检查错误类型与 `?` 转换规则。
2. 选择 `panic` 策略（unwind 或 abort）并检查传播边界。
3. 检查局部异常的启用条件与 `throw`/`throws` 类型匹配。
4. 检查分配失败钩子的可用性并生成诊断。

- **REQ-ERR-40**：实现**必须**按上述流程顺序执行本规格；任一步失败不得产出被验收的构建产物。

## 5. 错误码

- **ERR-ERR-01**：本文列出的错误行为**必须**以 §5 所示或[错误码注册表](../diagnostics/codes.zh-CN.md)登记的稳定错误码报告；未登记错误码不得出现在发布构建中。

### 5.1 诊断与约定（ERR-ERR-01，原 §5）

- 错误码类别：`LI-ERR-*`（异常特性与抛错规则）、`LI-PANIC-*`（运行时 panic 码）、`LI-MEM-*`（分配与内存）、`LI-FFI-*`（边界规则）；注册表见 `docs/diagnostics/codes.zh-CN.md`。
- 错误类型与 panic 码跨版本稳定；新增码只增不改。错误消息文本可以本地化，稳定码与结构化字段不可变。
- 可恢复错误**应该**用 `Result`；只有不变量破坏、编程错误或显式断言失败才使用 panic。库 API 不得把可恢复错误设计为 panic。

> **说明（非规范）**：错误码只增不改的规则保证跨版本工具与测试可以稳定匹配诊断；本地化文本不是接口契约。

## 6. 权限

本模块不定义运行时能力，也不新增权限种类。

- **REQ-ERR-60**：本文条款不得被解释为授予文件、网络、进程或环境变量访问权限；权限授予、声明与强制以[权限模型](../permissions/README.zh-CN.md)为准。

## 7. 量化指标

| 指标 | 目标 | 测量方法 | 样本量 | 口径 | 回退条件 |
|---|---|---|---|---|---|
| 成对条款与标题 | 中英条款 ID 集合相等，标题深度序列一致 | 运行 §9 中的检查脚本 | 全量文档 | 精确计数，缺失即失败 | 任一不一致即门禁失败 |
| 错误码引用 | 正文引用的错误码均在注册表登记 | 运行 §9 中的检查脚本 | 全量错误码 | 精确计数 | 存在未登记码即门禁失败 |
| 性能阈值 | 本文不设数值性能阈值 | 由[基准规范](../benchmarks/README.zh-CN.md)的 `BENCH-*` 条款给出 | 按基准规范 | 按基准规范 | 未实测不得声称通过 |

- **BENCH-ERR-01**：本文条款数 9 条、契约小节 4 节，中英两侧数量**必须**相等；测量方法为 §9 的脚本计数，样本为全量文档，回退条件为计数不等即失败。

## 8. 兼容版本

- 本文档冻结于 M0（`spec_version: 0.1.0`，状态 `frozen`）；语义变更只能由新 edition 引入，并至少提前一个 edition 给出废弃警告。
- 错误码与错误行为在 1.0.0 前保持稳定；新增或改变错误码**必须**更新[错误码注册表](../diagnostics/codes.zh-CN.md)并保持中英成对。
- **REQ-ERR-80**：版本变化**必须**按[门禁规范](../gates/README.zh-CN.md)记录证据；未在目标矩阵声明的目标不得被声称为已支持。

## 9. 验收用例

| 用例 | 类型 | 测试 | 通过标准 |
|---|---|---|---|
| AC-ERR-01 | 自动化脚本 | 运行本节检查脚本比较中英两侧条款 ID、验收用例 ID 与标题深度序列 | 输出 `ok=True` |
| AC-ERR-02 | 明确测试项 | `?` 转换、`panic` 传播、局部异常未启用（`LI-ERR-0001`）与分配失败钩子各有运行时用例 | 用例全部通过，无未预期失败 |
| AC-ERR-03 | 自动化脚本 | 检查正文所有错误码均在注册表登记 | 未登记错误码 0 个 |

### 9.1 验证关注点

以下为验收关注点（非规范）：

1. `?` 的 `Result`/`Option` 两种用途及混用限制必须各有正反用例；丢弃 `Result`/`Option` 值必须触发 `LI-LINT-0003`，并在 `@deny(unused_must_use)` 下升级为错误。
2. `panic=abort` 与 `panic=unwind` 的析构行为、`catch_unwind` 可用性、再次 panic 中止必须分别验证；裸机/实时目标要求 `unwind=true` 必须命中 `LI-TARGET-0003`。
3. panic 边界规则必须验证：可能展开到外部 ABI 边界且未完全捕获/未标注 `@abort_on_unwind` 的导出函数必须命中 `LI-FFI-0020`；`catch_unwind` 与 `catch` 互不捕获。
4. 局部异常在未启用条件下（`panic=abort`、裸机/实时或缺少 `exceptions` 特性）必须命中 `LI-ERR-0001`；`throw` 类型必须精确匹配 `throws` 类型；`catch` 块类型约束与匹配顺序必须验证。
5. 不可失败分配失败必须命中 `LI-MEM-0001`；无全局分配器目标必须命中 `LI-MEM-0020`；可失败路径必须保持容器不变量；编译器自身分配失败在最低设备线上必须可恢复并产生诊断。
6. 诊断的稳定码与结构化字段在本地化切换下保持不变。

### 9.2 验收检查脚本

```sh
python3 - <<'PY'
import re, sys
en = open('docs/language/06-errors.en.md', encoding='utf-8').read()
zh = open('docs/language/06-errors.zh-CN.md', encoding='utf-8').read()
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
rc = 'REQ-ERR'
ac = 'AC-ERR'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 9
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
