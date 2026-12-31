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

## 1. 默认模型：`Option`、`Result` 与 `?`

- `Option<T>`（`Some(T)` / `None`）与 `Result<T, E>`（`Ok(T)` / `Err(E)`）定义于 `core`，不依赖堆或运行时。全部可恢复错误默认通过返回值传播，零开销。
- `?` 后缀运算符：
  - 作用于 `Result<T, E>`：`Err(e)` 时提前返回 `Err(From::from(e))`；因此外层函数返回类型必须是 `Result<_, F>` 且 `F: From<E>`。
  - 作用于 `Option<T>`：`None` 时提前返回 `None`；外层返回类型必须是 `Option<_>`。
  - 两种用途不得在同一函数返回类型上混用；混合需要显式转换（`ok_or`、`ok_or_else` 等）。
- 表达式位置上的 `Result`/`Option` 值被丢弃时触发 `LI-LINT-0003`（默认警告，`@deny(unused_must_use)` 可升级为错误）。`?` 之外的隐式错误传播不存在：没有隐式异常、没有隐式 `From` 转换。
- 错误类型**应该**在 `std` 中实现 `Error` trait 并提供稳定诊断信息；跨库错误通过显式 `From` 实现转换。

## 2. `panic`

- **触发方式**：`panic!` 宏（标准库，提供中英文名）；标准库在运行时检查失败时触发（整数溢出/除零按 09、越界索引、`unwrap()` 于 `None`/`Err`、`RefCell` 借用冲突、`unreachable!`、失效的 `let else` 等）。
- **panic 负载**：稳定 panic 码（`LI-PANIC-*`）加类型化负载（`&'static str`、格式化消息或 `Box<dyn Any + Send>`）。稳定码必须始终可获取；人类可读文本由双语消息目录按当前语言选择，测试与工具**不得**依赖本地化文本，只依赖稳定码与结构化数据。
- **默认策略 `panic=abort`**：不链接任何展开运行时；触发 panic 时先向标准错误写出诊断（稳定码 + 本地化文本 + 位置，能力允许时），然后中止进程（或陷入目标定义的 trap）。**不**运行析构函数。核心语言与最小运行时中不存在展开表。
- **显式策略 `panic=unwind`**：必须显式写入构建档位，工具链链接自研展开运行时；栈展开时按 04 §1.2 运行析构函数；`catch_unwind` 可用；panic 钩子（`set_hook`）与回溯（`li_backtrace` 环境变量或构建选项）由标准库提供，符号化与回溯实现自研。展开期间析构函数再次 panic 导致立即中止。
- **裸机/实时**：强制 `panic=abort`；构建档位要求 `unwind=true` 的配置在该类目标上是编译错误（`LI-TARGET-0003`）。`catch_unwind` 在 `panic=abort` 下不存在。
- **`catch_unwind(f) -> Result<T, Box<dyn Any + Send>>`**：只在 `panic=unwind` 下存在；参数 `f: FnOnce() -> T + UnwindSafe`；`AssertUnwindSafe` 可显式断言。`catch_unwind` 只捕获 panic，**不**捕获局部异常；`catch` 也只捕获局部异常，**不**捕获 panic。
- **边界规则（硬性）**：panic **不得**跨 FFI 边界、任务边界、线程边界或裸机入口展开。跨 FFI 的展开是未定义行为，编译器**必须**在可判定时以编译错误拒绝：对于 `extern "C"` 等外部 ABI 的导出函数，若其函数体存在可能展开到边界的路径，且未用 `catch_unwind` 完全捕获、也未标注 `@abort_on_unwind`，则编译失败（`LI-FFI-0020`）。`@abort_on_unwind` 使边界处的中止成为已定义行为（诊断后中止）。从 li 调用外部 C/C++ 函数时，外部函数不得让异常穿过 li 栈帧；该约束属于 FFI 契约，由绑定生成器记录。
- 复盘与可观测性：panic 诊断含稳定码、位置、可选的调用回溯；`panic=abort` 下的回溯依赖自研的帧指针/展开表元数据，能力允许时输出。

## 3. 局部异常（显式可选）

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
- **入口**：`main` 可以声明 `throws E`；未捕获异常到达入口时，平台适配层打印稳定诊断码并以非零退出码结束（见 10）。
- **异常安全**：展开过程中析构函数必须保持不变量（禁止在析构中再次抛出或 panic；再次抛出导致中止）。

## 4. 分配失败

- 默认策略：不可失败的分配 API 失败即中止（`LI-MEM-0001` 诊断），不展开、不返回。
- 可失败 API：`try_alloc`、`try_reserve`、`try_push` 等显式返回 `Result<_, AllocError>`；`AllocError` 实现 `Error`。可失败路径在分配失败后必须保持容器与数据结构的不变量，调用方可以继续运行或诊断。
- 构建档位可设 `alloc_error = "abort" | "panic"`；`panic` 在 `unwind=false` 时退化为中止。该设置进入锁文件与构建来源证明。裸机上禁用全局分配器时，不可失败分配 API 不存在（`LI-MEM-0020`），必须使用可失败 API、显式分配器或 arena。
- 编译器与工具链本体的分配失败必须可恢复并输出明确诊断，不直接 `abort`（见 `spec/gates/` 最低设备门禁）。

## 5. 诊断与约定

- 错误码类别：`LI-ERR-*`（异常特性与抛错规则）、`LI-PANIC-*`（运行时 panic 码）、`LI-MEM-*`（分配与内存）、`LI-FFI-*`（边界规则）；注册表见 `spec/diagnostics/codes`。
- 错误类型与 panic 码跨版本稳定；新增码只增不改。错误消息文本可以本地化，稳定码与结构化字段不可变。
- 可恢复错误**应该**用 `Result`；只有不变量破坏、编程错误或显式断言失败才使用 panic。库 API 不得把可恢复错误设计为 panic。
