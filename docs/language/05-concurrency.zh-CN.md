---
title: 并发与原子
document_id: LI-SPEC-LANG-050
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: zh-CN
---

# 05 并发与原子

简体中文 | [English](05-concurrency.en.md)

## 1. 目的与非目标

本文规定 li 的并发语义：并发执行模型、`Send`/`Sync` 自动 trait 规则、原生线程接口约束、原子类型与内存顺序（内存模型）、同步原语与消息传递、`async`/`await` 的所有权与任务边界规则，以及相关目标特性与条件编译。核心语言零运行时；线程、锁、通道与执行器属于 `std` 的可选部分。

- **范围**：安全区静态排除数据竞争的规则、`Send`/`Sync` 组合表与手动实现约束、线程创建与作用域线程的签名约束、原子操作与内存顺序语义、同步原语与通道的库层概要、`async` 任务的所有权/取消/panic 传播规则、并发相关目标特性查询。
- **非目标**：具体调度算法或工作窃取实现（由标准库与官方库规范冻结）、锁自由数据结构的完整 API 清单（属 `libs/concurrency` 官方库）、死锁/活锁/饥饿的避免策略（非 UB，由使用方负责）、嵌入式中断与临界区的具体规则（在嵌入式和并发库规范中冻结）。

本文面向运行时与标准库开发者、编译器并发检查与后端实现者、并发库作者与安全规范评审者。§1–§7 为规范条款；摘要、范围、读者指南、术语表、标注为“说明（非规范）”的块及末尾验证与关系说明均为非规范内容。代码与语义示例默认使用英文拼写。

- **REQ-CONC-01**：本文的规范性要求是 §3–§8 中带 `REQ-`、`ERR-`、`BENCH-` 编号的条目；示例与“说明（非规范）”不构成额外要求。
- **REQ-CONC-02**：本文不得被解释为授予超出 §6 所列的权限；与其他规范冲突时按[术语表](../glossary/README.zh-CN.md) §2.2 的归属划分处理。

## 2. 术语引用

### 2.1 规范用语与术语

本文使用 `AGENTS.md` R9 的 RFC 2119 风格用语。术语以 `docs/glossary/` 为准；首次出现给出另一语言。本文关键术语：

| 中文 | English | 含义 |
|---|---|---|
| 数据竞争 | data race | 不同线程对同一非原子内存位置的两次访问，至少一次为写且无 `happens-before` 关系 |
| 原子类型 | atomic type | 提供显式内存顺序的并发基础类型 |
| 内存顺序 | memory ordering | 原子操作携带的同步与可见性约束 |
| 执行器 | executor | 驱动和调度 `async` 任务的运行时组件，属于标准库可选部分 |
| 同步原语 | synchronization primitive | 提供互斥、条件等待或一次性初始化的并发库设施 |

> **说明（非规范）**：本文以 C11/C++20 内存模型作为语义参照，但规范约束的是 li 程序的可观察行为与编译器/后端的义务，而非要求复用外部实现。

### 2.2 相关规范

| 规范 | 关系 |
|---|---|
| [03 类型系统](03-types.zh-CN.md) | 定义自动 trait、`Sized` 与对象安全 |
| [04 所有权、借用与内存模型](04-memory.zh-CN.md) | 定义借用规则、`unsafe`、`Pin` 与析构 |
| [06 错误处理、panic 与分配失败](06-errors.zh-CN.md) | 定义 panic/展开与边界规则 |
| [08 FFI 与 ABI](08-ffi.zh-CN.md) | 定义 FFI 边界与原子符号/ABI 约束 |
| [11 目标配置与条件编译](11-conditional-compilation.zh-CN.md) | 定义并发相关目标特性与 `@cfg` |
| [诊断码注册表](../diagnostics/codes.zh-CN.md) | 定义 `LI-CONC-*`、`LI-FFI-*` 等错误码 |
| [术语表](../glossary/README.zh-CN.md) | 本文术语的权威定义 |
| [出口门禁](../gates/README.zh-CN.md) | 规定各里程碑的并发与内存模型验收要求 |

## 3. 接口契约

本章是本文的接口契约。每个小节对应一条编号条款 `REQ-CONC-NN`，条款编号与英文版逐一对应；小节内的表格、代码块与规则列表同属该条款。

### 3.1 模型概览（REQ-CONC-10，原 §1）

- 并发原语是**原生线程**（操作系统线程，`std::thread` 提供，目标特性 `threads`）。核心语言零运行时；线程、锁、通道与执行器属于标准库（`std`）的可选部分，不使用时不被链接。
- 安全区**静态禁止数据竞争**：所有权与借用规则保证不存在无同步的共享可变访问，`Send`/`Sync` 约束保证跨线程传递和共享的值是安全的。
- 共享内存的并发访问只能通过显式同步：原子类型、`Mutex`、`RwLock`、`Once`/`OnceLock`、`Condvar`、`Barrier`，或消息传递（通道/所有权转移）。
- 裸机与无 OS 目标：`Send`/`Sync` 语义仍然适用；线程 API 不存在；中断上下文与主上下文的共享必须通过 `unsafe` 或库提供的临界区抽象，相关规则在嵌入式和并发库规范中冻结。
- 死锁、活锁与饥饿不是未定义行为；由使用方负责。

> **说明（非规范）**：安全区排除的是数据竞争（UB），而不是所有并发进展性问题；死锁等活性问题属于程序逻辑与库设计范畴。

### 3.2 `Send` / `Sync` 规则（REQ-CONC-11，原 §2）

| 类型构造 | `Send` | `Sync` |
|---|---|---|
| `T` 为原始类型、`String`、`Vec<T>` 等 | 当且仅当所有字段/元素 `Send` | 当且仅当所有字段/元素 `Sync` |
| `&T` | 当且仅当 `T: Sync` | 当且仅当 `T: Sync` |
| `&mut T` | 当且仅当 `T: Send` | 当且仅当 `T: Sync` |
| `*const T` / `*mut T` | 否 | 否 |
| `Rc<T>`、`Gc<T>`、`GcWeak<T>` | 否 | 否 |
| `Arc<T>`（含 `Weak<T>`） | 当且仅当 `T: Send + Sync` | 当且仅当 `T: Send + Sync` |
| `Cell<T>`、`RefCell<T>` | 当且仅当 `T: Send` | 否 |
| `UnsafeCell<T>` | 当且仅当 `T: Send` | 否 |
| `Mutex<T>`、`RwLock<T>` | 当且仅当 `T: Send` | `Mutex<T>` 当且仅当 `T: Send`；`RwLock<T>` 当且仅当 `T: Send + Sync` |
| 锁守卫 `MutexGuard<'a, T>`、`RwLockReadGuard`、`RwLockWriteGuard` | 否 | 当且仅当 `T: Sync` |
| 原子类型 `Atomic*<T>` | 是 | 是 |
| `dyn Trait + Send` / `dyn Trait + Sync` | 仅有写出的自动 trait 约束 | 同左 |

- 结构体、枚举、元组、数组、闭包与 future 的 `Send`/`Sync` 由编译器按字段/捕获**结构性推导**。不透明类型 `impl Trait` 泄漏隐藏类型对应的自动 trait。
- 手动实现只允许 `unsafe impl Send for T` / `unsafe impl Sync for T`（自动 trait 定义于 `core`，用户不得重定义）；实现者对不变量负责，并计入审计统计。
- `static` 不可变项的类型**必须** `Sync`；`static mut` 的访问需要 `unsafe`（见 `04-memory`）。

> **说明（非规范）**：表中“当且仅当”表示充要条件；结构性推导对复合类型逐个字段应用同一规则。手动实现不改变结构性检查之外的其他自动 trait 规则。

### 3.3 线程（REQ-CONC-12，原 §3）

- `std::thread::spawn(f)` 要求 `F: FnOnce() -> T + Send + 'static` 且 `T: Send`，返回 `JoinHandle<T>`；`join(self) -> Result<T, JoinError>`，`JoinError` 表示任务 panic 或被取消，不表示数据竞争。
- **作用域线程** `thread::scope(|s| ...)`：`s.spawn(f)` 允许闭包借用外层变量，借用不得超出作用域；作用域结束前隐式 join 所有未 join 的线程（若 panic 则按规则传播）。
- 线程局部存储 `thread_local!` 是显式 API；其值不要求 `Send`。
- 无 `threads` 特性的目标上，`std::thread` 的线程创建 API 不存在（编译错误），`Send`/`Sync` 与同步原语（如自旋锁、无锁队列）仍可使用。

> **说明（非规范）**：`JoinError` 不表示数据竞争，因为安全区已静态排除数据竞争；它区分 panic 与取消等任务终止情形。

### 3.4 原子与内存顺序（REQ-CONC-13，原 §4）

- 原子类型：`AtomicBool`、`AtomicU8/16/32/64`、`AtomicI8/16/32/64`、`AtomicUsize`/`AtomicIsize`、`AtomicPtr<T>`；`AtomicU128`/`AtomicI128` 仅在目标特性 `atomic.128` 存在时可用。宽度不可用的原子类型**不得**静默回退到锁；编译错误（`LI-CONC-0001`）。标准库可以提供显式启用的软件回退类型，但其类型名与原子类型不同、必须显式选择。
- `AtomicPtr<T>` 的读写保持指针的来源（provenance）；地址运算与解引用规则遵循 `04-memory` 与 `08-ffi` 的 `unsafe` 契约。
- **内存顺序** `MemoryOrdering`：`Relaxed`、`Acquire`、`Release`、`AcqRel`、`SeqCst`。每个原子操作**必须**显式给出顺序实参，无默认值；`load` 只接受 `Relaxed`/`Acquire`/`SeqCst`，`store` 只接受 `Relaxed`/`Release`/`SeqCst`，其他组合是 `LI-CONC-0002`。
- 操作集合：`load`、`store`、`swap`、`compare_exchange(current, new, success, failure)`、`compare_exchange_weak`、`fetch_add`、`fetch_sub`、`fetch_and`、`fetch_or`、`fetch_xor`、`fetch_max`、`fetch_min`、`fetch_nand`（按类型可用性）；比较交换的 `failure` 顺序不得强于 `success`，且不得为 `Release`/`AcqRel`（`LI-CONC-0003`）。独立栅栏 `fence(Acquire | Release | AcqRel | SeqCst)`。
- **语义**：遵循 C11/C++20 内存模型。每个原子对象有修改顺序（modification order），所有线程对该顺序的观察一致（coherence：读-读、读-写、写-写、写-读一致性）。`synchronizes-with`：释放操作与读取其所写值的获取操作同步。`happens-before` = 程序顺序 + 同步关系 + 传递闭包。`SeqCst` 操作存在一个与 `happens-before` 一致的所有线程共同认可的全序。`Relaxed` 只保证原子性与修改顺序一致性，不建立同步。
- **数据竞争**：不同线程对同一非原子内存位置的两次访问，至少一次为写、且两次访问之间没有 `happens-before` 关系，即为数据竞争，是未定义行为。对原子位置的并发访问按上述模型定义良好，不是数据竞争。
- 安全区通过 `Send`/`Sync` 与借用规则排除非原子数据竞争；只有 `unsafe`（含 FFI 边界）可以引入 C11 式数据竞争 UB。
- **后端义务**：编译器与后端**必须**为目标架构生成正确的原子指令与内存屏障（如 ARM/AArch64 的 acquire/release 与 `seq_cst` 映射），**不得**删除、复制、拆分或重排会违反上述模型的原子操作。跨架构内存模型正确性属于 M4–M6 的验收项。

> **说明（非规范）**：原子操作的顺序参数没有默认值是显式优先原则的直接体现；`compare_exchange` 的 success/failure 顺序约束保证失败路径不会引入比成功路径更强的同步。

### 3.5 同步原语与消息传递（标准库概要）（REQ-CONC-14，原 §5）

- `Mutex<T>`：`lock() -> LockResult<MutexGuard<'_, T>>`、`try_lock()`；守卫析构时解锁；`RwLock<T>` 提供读/写守卫；`Condvar` 与 `Mutex` 配对使用；`Barrier`；`Once`/`OnceLock`（初始化恰一次，且安全发布）。
- **中毒（poisoning）**：在 `panic=unwind` 下，线程持有锁守卫时 panic 会把锁标记为中毒，后续 `lock()` 返回 `Err(PoisonError<Guard>)`，调用方必须显式处理（`into_inner` 或 `unwrap`）；`panic=abort` 下进程终止，不存在可观察的中毒状态。中毒是库层约定，不是内存安全机制。
- **通道**：`std::sync::mpsc` 提供多生产者单消费者通道，`Sender<T>: Send`（`T: Send` 时可跨线程），`Receiver<T>` 不 `Clone`、不 `Sync`（但 `Send` 当 `T: Send`）；`sync_channel(n)` 为有界通道；发送值的所有权经通道转移，接收方获得所有权。
- 原子智能指针（如 `Arc`）与锁的组合必须满足 `Send`/`Sync` 表；无锁数据结构属于 `libs/concurrency` 官方库，必须通过确定性压力测试与模型检验/模糊测试。

> **说明（非规范）**：本节给出标准库并发 API 的语义概要；具体 API 清单在标准库里程碑冻结。

### 3.6 `async`/`await` 与所有权（REQ-CONC-15，原 §6）

- `async fn`、`async` 块、`async move` 块与 `.await` 脱糖为状态机 future，实现 `Future` trait；核心语言不引入隐式装箱或堆分配，future 的大小在编译期确定。
- `Future`：`fn poll(self: Pin<&mut Self>, cx: &mut Context<'_>) -> Poll<Self::Output>`；`Poll<T> = Ready(T) | Pending`；`Context` 持有 `Waker`。future 一旦返回 `Ready` 就不得再次 `poll`（违反是库契约错误，执行器责任）。
- **执行器属于标准库可选部分**，可替换：`std` 定义 `Future`、`Waker`、`Context`、`block_on` 与基础 `spawn`/`JoinHandle` 契约；工作窃取、定时器、IO 反应器等在执行器/官方库中实现。**没有使用 `async` 的程序不链接执行器**。目标特性 `threads` 不存在时 `std` 的多线程执行器不可用；裸机/实时目标可以完全禁用 `async`，或使用库提供的无堆协程，且不链接执行器。
- **所有权统一规则**：`async` 块内的借用与同步代码相同；跨 `.await` 存活的局部值被存入状态机；`move` 块按值捕获；future 不得比其借用的值活得更久（借用检查统一）。future 的 `Send` 由编译器结构性推导：跨 `.await` 持有的所有值都 `Send` 时 future 才 `Send`。多线程执行器要求 `F: Future + Send + 'static`；单线程执行器可以接受非 `Send` future；选择哪个执行器决定调用点约束，必须显式。
- **取消**：丢弃 future 即在当前 `.await` 点取消，析构器按 `04-memory` 规则运行；`async fn` 的取消安全性必须在文档中声明（`# Cancel safety` / `# 取消安全`），lint 检查。
- **任务 panic 传播**：在 `panic=unwind` 下，任务边界捕获展开，panic 负载保存到 `JoinHandle`，等待该句柄得到 `JoinError`（被分离的任务丢弃错误，仅通过显式 panic 钩子报告）；在 `panic=abort` 下任务 panic 终止整个进程。panic **不得**跨任务边界展开。结构化并发原语（如任务作用域）必须遵守同一规则。
- 0.1.0 中 trait 方法**不得**直接写 `async fn`；异步 trait 方法通过关联类型或返回 `impl Future` 的模式表达，具体形式在标准库规范中冻结。

> **说明（非规范）**：`async` 的零成本特性来自状态机与 `Pin`，而非线程或堆分配；执行器选择不影响 future 值本身的类型，但决定调用点所需的 `Send`/生命周期约束。

### 3.7 目标特性与条件编译（REQ-CONC-16，原 §7）

并发相关目标特性（完整清单见 `11-conditional-compilation`）：`threads`、`atomic.8`、`atomic.16`、`atomic.32`、`atomic.64`、`atomic.128`、`atomic.fence`。程序通过 `target::has(...)` 与 `@cfg(...)` 查询；`@cfg` 不匹配的代码不参与类型检查与代码生成（但仍须可解析）。

## 4. 流程

本章描述使用本规格的操作流程，不新增语义规则。

1. 推导并检查 `Send`/`Sync` 自动 trait。
2. 校验原子类型的合法内存顺序与同步原语约束。
3. 检查 `async` 状态机跨 `await` 的所有权与 `Send` 约束。

- **REQ-CONC-40**：实现**必须**按上述流程顺序执行本规格；任一步失败不得产出被验收的构建产物。

## 5. 错误码

- **ERR-CONC-01**：本文列出的错误行为**必须**以 §5 所示或[错误码注册表](../diagnostics/codes.zh-CN.md)登记的稳定错误码报告；未登记错误码不得出现在发布构建中。

本文不引入独立错误码。下列是 §3 引用的错误码，全部登记在[错误码注册表](../diagnostics/codes.zh-CN.md)，含义以该表为准：

`LI-CONC-0001`, `LI-CONC-0002`, `LI-CONC-0003`

## 6. 权限

本模块不定义运行时能力，也不新增权限种类。

- **REQ-CONC-60**：本文条款不得被解释为授予文件、网络、进程或环境变量访问权限；权限授予、声明与强制以[权限模型](../permissions/README.zh-CN.md)为准。

## 7. 量化指标

| 指标 | 目标 | 测量方法 | 样本量 | 口径 | 回退条件 |
|---|---|---|---|---|---|
| 成对条款与标题 | 中英条款 ID 集合相等，标题深度序列一致 | 运行 §9 中的检查脚本 | 全量文档 | 精确计数，缺失即失败 | 任一不一致即门禁失败 |
| 错误码引用 | 正文引用的错误码均在注册表登记 | 运行 §9 中的检查脚本 | 全量错误码 | 精确计数 | 存在未登记码即门禁失败 |
| 性能阈值 | 本文不设数值性能阈值 | 由[基准规范](../benchmarks/README.zh-CN.md)的 `BENCH-*` 条款给出 | 按基准规范 | 按基准规范 | 未实测不得声称通过 |

- **BENCH-CONC-01**：本文条款数 12 条、契约小节 7 节，中英两侧数量**必须**相等；测量方法为 §9 的脚本计数，样本为全量文档，回退条件为计数不等即失败。

## 8. 兼容版本

- 本文档冻结于 M0（`spec_version: 0.1.0`，状态 `frozen`）；语义变更只能由新 edition 引入，并至少提前一个 edition 给出废弃警告。
- 错误码与错误行为在 1.0.0 前保持稳定；新增或改变错误码**必须**更新[错误码注册表](../diagnostics/codes.zh-CN.md)并保持中英成对。
- **REQ-CONC-80**：版本变化**必须**按[门禁规范](../gates/README.zh-CN.md)记录证据；未在目标矩阵声明的目标不得被声称为已支持。

## 9. 验收用例

| 用例 | 类型 | 测试 | 通过标准 |
|---|---|---|---|
| AC-CONC-01 | 自动化脚本 | 运行本节检查脚本比较中英两侧条款 ID、验收用例 ID 与标题深度序列 | 输出 `ok=True` |
| AC-CONC-02 | 明确测试项 | `Send`/`Sync` 负向用例被拒绝；并发用例在单线程与多线程下可观察结果一致 | 用例全部通过，无未预期失败 |
| AC-CONC-03 | 自动化脚本 | 检查正文所有错误码均在注册表登记 | 未登记错误码 0 个 |

### 9.1 验证关注点

以下为验收关注点（非规范）：

1. `Send`/`Sync` 表必须由正反用例覆盖，尤其是 `Arc`、`Mutex`/`RwLock`、锁守卫、`Cell`/`RefCell`、原始指针与 `dyn Trait` 自动 trait 约束。
2. 原子操作缺少顺序参数或顺序组合非法必须分别命中 `LI-CONC-0002`、`LI-CONC-0003`；目标缺少对应原子宽度时，未显式选择回退类型必须产生编译错误 `LI-CONC-0001`，不得静默降级到锁。
3. 内存模型语义（修改顺序一致性、`synchronizes-with`、`happens-before`、`SeqCst` 全序、`Relaxed` 无同步）必须作为跨架构测试与模型检验/模糊测试的依据；跨架构内存模型正确性属于 M4–M6 验收项。
4. 数据竞争仅可在 `unsafe` 或 FFI 边界引入；安全区构造必须静态拒绝非原子数据竞争。
5. 任务边界不得展开；取消、任务 panic 与 `JoinError` 行为在 `panic=unwind` 与 `panic=abort` 下必须分别验证。
6. 不使用 `async` 的程序不得链接执行器；无 `threads` 特性时线程创建 API 不可用。

### 9.2 验收检查脚本

```sh
python3 - <<'PY'
import re, sys
en = open('docs/language/05-concurrency.en.md', encoding='utf-8').read()
zh = open('docs/language/05-concurrency.zh-CN.md', encoding='utf-8').read()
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
rc = 'REQ-CONC'
ac = 'AC-CONC'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 12
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
