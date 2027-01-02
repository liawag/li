---
title: FFI、ABI 与系统边界
document_id: LI-SPEC-LANG-080
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: zh-CN
---

# 08 FFI、ABI 与系统边界

简体中文 | [English](08-ffi.en.md)

## 1. 目的与非目标

本文档（`LI-SPEC-LANG-080`）是 li 语言 0.1.0 的规范性规格，定义与外部语言和系统 ABI 交互的边界：ABI 名称、符号与链接名、布局与 FFI 安全类型、调用约定与边界语义、外部接口描述（external interface description）与绑定生成、内联汇编、动态链接，以及审计和跨目标 C ABI 符合性测试。本文档在 M0 冻结；链接器细节在 M4 链接器规范中冻结。

- 明确跨语言边界的显式声明形式与不安全契约文档要求。
- C ABI 与目标平台系统 ABI 的调用约定、符号规则、类型布局与可变参数规则。
- 外部接口描述的最小信息集、锁文件与构建来源证明（build provenance）集成、绑定生成器约束。
- 内联汇编的 `unsafe` 约束、动态链接能力授权、运行时符号解析失败行为。

- 不承诺直接编译或调用 C++ 源码；C++ 绑定必须经稳定的 `extern "C"` 接口或显式绑定生成。
- 不定义目标平台的全部 ABI 寄存器与栈规则；这些规则由目标描述与对应 C ABI 标准共同定义。
- 不提供隐式 FFI 调用、自动 C++ 名字查找或跨边界隐式异常展开。
- 不规定绑定生成器的具体命令行接口、输出文件格式或内部实现。

- 编译器前端与类型系统实现者：读 §4、§5 与 [04-memory.md](04-memory.zh-CN.md)、[06-errors.md](06-errors.zh-CN.md)。
- 后端、链接器与目标描述维护者：读 §2–§5、§8 与 [链接器规范](../linker/README.zh-CN.md)、[Tier 矩阵](../targets/README.zh-CN.md)。
- 绑定生成器与跨语言库作者：读 §1、§4、§6、§9。
- 审计与安全评审者：读 §4、§5、§7、§9 与 [权限模型](../permissions/README.zh-CN.md)。

- **REQ-FFI-01**：本文的规范性要求是 §3–§8 中带 `REQ-`、`ERR-`、`BENCH-` 编号的条目；示例与“说明（非规范）”不构成额外要求。
- **REQ-FFI-02**：本文不得被解释为授予超出 §6 所列的权限；与其他规范冲突时按[术语表](../glossary/README.zh-CN.md) §2.2 的归属划分处理。

## 2. 术语引用

### 2.1 规范用语与术语

本文档遵循 `AGENTS.md` R9 的 RFC 2119 用语：**必须 / MUST**、**不得 / MUST NOT**、**应该 / SHOULD**、**可以 / MAY**。第 1–9 节为规范性条款；标注“说明（非规范）”的段落、代码示例及第 10–13 节的汇总、验证建议与链接不引入新要求。

| 术语 | English | 含义 |
|---|---|---|
| 外部函数接口 | FFI (foreign function interface) | li 与外部语言或系统 ABI 相互调用的显式边界。 |
| 应用二进制接口 | ABI (application binary interface) | 调用约定、参数传递、符号与布局规则的集合。 |
| 外部接口描述 | external interface description | 记录 FFI 暴露面的机器可读契约。 |
| 布局描述 | layout description | 记录尺寸、对齐、字段偏移与端序的机器可读描述。 |
| 符号修饰 | symbol mangling | 把语言内部项映射为链接器可见符号名的规则。 |
| 端序 | endianness | 多字节值的字节排列顺序。 |
| 展开 | unwinding | panic 或局部异常沿调用栈传播并执行析构的机制。 |
| 能力 | capability | 对文件、网络、进程、环境变量或系统调用的显式授权单位。 |

### 2.2 相关规范

- [02-grammar.md](02-grammar.zh-CN.md)：`extern` 块、`@export`、`@link`、`@link_name` 等文法与属性位置。
- [03-types.md](03-types.zh-CN.md)：裸指针、函数指针、未定长类型与布局分类。
- [04-memory.md](04-memory.zh-CN.md)：`unsafe` 边界与审计、内存模式。
- [06-errors.md](06-errors.zh-CN.md)：panic、局部异常与展开边界。
- [07-generics-traits-macros.md](07-generics-traits-macros.zh-CN.md)：内部符号修饰与过程宏原生接口。
- [09-numerics-strings.md](09-numerics-strings.zh-CN.md)：数值表示与文本编码。
- [链接器规范](../linker/README.zh-CN.md)、[Tier 矩阵](../targets/README.zh-CN.md)、[清单与锁文件规范](../manifest/README.zh-CN.md)、[权限模型](../permissions/README.zh-CN.md)、[诊断规范](../diagnostics/README.zh-CN.md)、[门禁规范](../gates/README.zh-CN.md)。

## 3. 接口契约

本章是本文的接口契约。每个小节对应一条编号条款 `REQ-FFI-NN`，条款编号与英文版逐一对应；小节内的表格、代码块与规则列表同属该条款。

### 3.1 范围（REQ-FFI-10，原 §1）

- li 只承诺与 **C ABI**（含各目标平台派生的系统 ABI）以及显式扩展开关的其它 ABI 互操作；不承诺直接编译或调用 C++ 源码。C++ 绑定必须经 `extern "C"` 稳定接口或显式绑定生成。
- 所有跨语言边界都是**显式**的：`extern` 块、`@export`、`@link_name`、`@link` 与外部接口描述；语言**不**提供隐式 FFI 调用或自动 C++ 名字查找。
- FFI 声明与调用属于 `unsafe` 边界，其安全契约**必须**在绑定或函数文档中声明（见 [04-memory.md](04-memory.zh-CN.md) §4）。

> **说明（非规范）**：调用者遵守安全契约是构造安全值的前提；FFI 边界本身不会把外部行为自动转换为安全区保证。

### 3.2 ABI 名称（REQ-FFI-11，原 §2）

| ABI 名 | 含义 | 可用性 |
|---|---|---|
| `"li"` | li 内部调用约定；默认值；不跨编译器版本稳定 | 所有目标 |
| `"C"` | 平台 C ABI（System V AMD64、AAPCS64、Windows x64 等按目标确定） | 所有目标 |
| `"system"` | 目标默认系统调用约定；在多数目标等价于 `"C"` | 所有目标 |
| `"cdecl"`、`"stdcall"`、`"fastcall"`、`"vectorcall"` | x86 32 位调用约定扩展 | 仅对应 32 位 x86 目标 |
| `"win64"`、`"sysv64"` | 显式选择 x86-64 调用约定 | 仅 x86-64 目标 |

- 未在目标支持列表中的 ABI 名或调用约定是 `LI-FFI-0001`；ABI 名大小写敏感。
- 每个目标的 ABI 细节（参数分类、寄存器、栈对齐、可变参数、结构体返回）由目标描述与 C ABI 标准共同定义，并在目标的符合性测试中验证。

> **说明（非规范）**：`"li"` 仅用于同一编译版本进程内的内部调用，不能作为外部接口的稳定 ABI；跨语言边界应使用 `"C"`、`"system"` 或与目标匹配的显式约定。

### 3.3 符号与链接名（REQ-FFI-12，原 §3）

- 内部符号（`"li"` ABI、泛型实例、trait 实现在内）使用**版本化稳定符号修饰**：`_LI` 前缀 + 版本 + 包源 ID 哈希 + 项路径 + 泛型实参规范化编码；同一实例在任何编译单元与增量缓存中产生相同符号（见 [07-generics-traits-macros.md](07-generics-traits-macros.zh-CN.md) §1）。具体编码在 M1 冻结并带版本号。
- 外部符号遵循目标平台 C 符号规则（通常为下划线或原名）；名字**必须**是 ASCII 标识符或由 `@link_name("...")` 显式指定。
- 导出 li 函数给外部调用：`@export(abi = "C", name = "foo")`；导出名**必须**是稳定 ASCII 符号名，进入接口描述与锁文件。未写 `name` 时使用函数标识符本身，此时**必须**是 ASCII。
- 导入外部符号：`extern "C" { fn foo(...) -> T; }` 默认链接名与 `foo` 相同；可用 `@link_name("bar")` 覆盖。
- 库声明：`@link(kind = "static" | "dynamic", name = "...")` 作用于 `extern` 块；未声明 `@link` 的 `extern` 块由链接器按系统默认库集合解析（仅对系统 ABI）。链接顺序与重复符号规则在链接器规范（M4）冻结，但**必须**确定性。
- 内部符号与外部符号**不得**发生名字冲突；`@link_name` 与 `@export` 名称在包内**必须**唯一（`LI-FFI-0002`）。

```li
extern "C" {
    @link_name("abs")
    fn c_abs(x: i32) -> i32;
}

@export(abi = "C", name = "add_i32")
fn add_i32(a: i32, b: i32) -> i32 { a + b }
```

上例仅示意导入与导出声明形式；实际属性语法以 [02-grammar.md](02-grammar.zh-CN.md) §8 为准，函数签名必须满足 §4 的 FFI 类型规则。

### 3.4 布局与 FFI 安全类型（REQ-FFI-13，原 §4）

- 显式布局：`@repr(C)` 按平台 C 规则排列字段；`@repr(li-stable)` 使用 li 定义的规范布局（字段声明顺序、显式对齐、固定端序与判别布局，版本化）；`@repr(packed)`/`@repr(packed(N))` 按 1/N 字节打包；`@repr(transparent)` 只有一个非零大小字段，布局与 ABI 等同该字段；`@repr(integer)`/`@repr(u8)` 等用于枚举判别类型。
- **FFI 安全类型**（可出现在 `extern` 接口的类型）：
  - 固定宽度整数 `i8`–`i128`、`u8`–`u128`、`isize`、`usize`、`f32`、`f64`；`bool`（C `_Bool` 兼容，0/1）；裸指针 `*const T`/`*mut T`；`fn` 指针（带 ABI）；
  - `@repr(C)`、`@repr(li-stable)`、`@repr(transparent)` 的 `struct`/`enum`/`union`，且所有字段为 FFI 安全类型；
  - 定长数组 `[T; N]`；`()`（作为无返回值）。
- **FFI 不安全类型**（直接出现在外部接口或跨边界按值传递是 `LI-FFI-0003`）：`f16`/`f128`（除非目标声明软件或硬件 ABI 支持）、`char`（Unicode 标量，不是 C 字符类型）、`str`/`String`、`dyn Trait`、`impl Trait`、`!`、未定长类型、`&T`/`&mut T`（在外部接口中必须以裸指针表示，或由绑定生成器转换）、带析构器的类型、非 `repr(C)`/`repr(li-stable)` 的复合类型、联合体按值（除显式 ABI 外）。
- 可变参数 `...` 只允许在 `extern` 声明中，且仅对支持该 ABI 的目标；调用时必须满足 C 默认实参提升规则（li 不提供隐式提升，绑定必须显式传递提升后的类型；`LI-FFI-0004`）。
- 未定长结构体**不得**用于 FFI（`LI-FFI-0005`）。
- 布局计算**必须**拒绝尺寸或对齐溢出（`LI-FFI-0006`）；`@repr(C)` 的 `bool`/枚举表示与 C 的对应关系在目标描述中声明。
- `@repr(packed)` 字段的引用**不得**产生未对齐引用（`LI-FFI-0007`）；访问打包字段必须按值复制或使用 `unsafe` 指针读取。

| 布局属性 | 布局规则 |
|---|---|
| `@repr(C)` | 按平台 C 规则排列字段 |
| `@repr(li-stable)` | li 定义的规范布局：声明顺序、显式对齐、固定端序、判别布局，带版本 |
| `@repr(packed)` / `@repr(packed(N))` | 按 1 字节或 N 字节打包 |
| `@repr(transparent)` | 恰有一个非零大小字段，布局与 ABI 等同该字段 |
| `@repr(integer)` / `@repr(u8)` 等 | 选择枚举判别类型 |

> **说明（非规范）**：FFI 安全类型清单给出跨边界类型层面的必要条件，不替代函数自身的安全契约；例如裸指针是 FFI 安全类型，但解引用仍须满足 `unsafe` 契约。

### 3.5 调用约定与边界语义（REQ-FFI-14，原 §5）

- `extern "ABI" fn(...) -> T` 为导入声明；`@export` 函数为导出；两者都按所选 ABI 传递参数与返回值。结构体的寄存器/栈传递、隐藏返回指针、空结构体与零大小类型**必须**遵循目标 C ABI。
- **展开边界（硬性）**：panic 或局部异常**不得**跨 FFI 边界展开。导出函数若可能展开到边界，**必须**在函数体内用 `catch_unwind` 完全捕获，或标注 `@abort_on_unwind`（命中时诊断后中止）；否则编译错误 `LI-FFI-0020`。从 li 调用外部函数时，外部异常穿过 li 栈帧是 UB；绑定必须声明 `noexcept` 契约或提供包装。
- 外部函数返回的无效值（无效 `bool`、`char`、枚举判别值、空引用、未对齐引用、非法 UTF-8 的 `str`）在 li 侧构造引用或安全值时是 UB；绑定**必须**验证后再构造安全类型。
- 分配器所有权：跨 FFI 传递的堆内存**必须**由分配它的同一分配器或模块释放；不得用 li 分配器分配后由外部 `free` 释放（或反之），除非接口显式声明使用系统分配器并提供对应释放函数。
- 外部 `static`：只读 `static` 可安全读取；`static mut` 访问需要 `unsafe`。外部符号的地址稳定性与线程安全由声明方负责。
- `errno`、线程局部存储与平台错误码通过独立的外部接口描述声明，不依赖隐式全局状态。

```li
extern "C" {
    fn external_compute(x: i32) -> i32;
}

@export(abi = "C", name = "safe_entry")
fn safe_entry(x: i32) -> i32 {
    /* 中文：调用外部函数必须满足安全契约并处于 unsafe 边界。 */
    /* English: Calling an external function must satisfy its safety contract and lie inside an unsafe boundary. */
    unsafe { external_compute(x) }
}
```

上例仅示意导入与导出声明；实际调用外部函数需要满足 `unsafe` 调用规则与契约。

### 3.6 外部接口描述与绑定生成（REQ-FFI-15，原 §6）

- 每个跨包或跨语言的 FFI 暴露面**必须**有一份**外部接口描述**（机器可读）：库名与版本、稳定 ASCII 符号名、ABI 名、调用签名、参数/返回布局（尺寸、对齐、偏移、端序）、所有权与错误约定、展开行为（`abort`/禁止跨边界）。
- 接口描述进入锁文件与构建来源证明（见 [清单规范](../manifest/README.zh-CN.md)），并在符号或布局变化时使缓存失效；缺少接口描述的外部函数声明只能用于当前包内的开发构建，发布包**必须**完整。
- 绑定生成器（M8–M9）从 C 头文件或接口描述生成 li 声明，**必须**：为每个 `unsafe` 函数生成安全契约文档；对枚举、位域、联合体、可变参数、函数指针做显式映射；对无法保证安全的签名不生成安全包装；生成结果进入审计。
- ABI 兼容性检查：依赖包或外部库的 ABI 版本不匹配是 `LI-FFI-0008`；接口描述哈希不匹配在链接或构建计划阶段拒绝。

| 接口描述字段 | 必须记录的内容 |
|---|---|
| 标识 | 库名与版本 |
| 符号 | 稳定 ASCII 符号名 |
| 调用 | ABI 名与调用签名 |
| 布局 | 参数与返回的尺寸、对齐、偏移、端序 |
| 语义 | 所有权与错误约定 |
| 边界 | 展开行为（`abort`/禁止跨边界） |

### 3.7 内联汇编（REQ-FFI-16，原 §7）

- `asm!(template, operands..., options...)` 是 `unsafe` 操作；模板为字符串字面量，操作数带显式约束（寄存器类别、读写方向、`inout`），clobber 列表**必须**显式声明（含条件码、内存、栈指针等）。
- 语法与约束字母按目标架构在目标描述中定义；未知约束或不可满足的寄存器分配是 `LI-FFI-0009`。
- 汇编**不得**：破坏调用约定而未声明 clobber；修改栈指针；跨越内存模型约束执行未声明的内存访问；依赖未声明的目标特性。违反由 `unsafe` 契约负责。
- `global_asm!` 等价机制在标准库或内联汇编规范中冻结；独立汇编文件由自研汇编器与链接器处理（见目标与工具链规范）。

### 3.8 动态链接与运行时边界（REQ-FFI-17，原 §8）

- 默认产物为**静态自包含原生二进制**，不依赖外部动态库（系统调用除外）。动态链接必须显式开启（构建档位或 `@link(kind="dynamic")`），并进入锁文件与构建来源证明。
- 动态符号解析遵循目标平台 ABI（PLT/GOT、重定位、符号版本）；解析失败必须在启动时给出稳定诊断并退出，不静默继续。
- 动态库加载（`dlopen` 等）属于可选的平台抽象层 API，只能在显式能力授权下使用；函数指针的 ABI 必须显式标注。
- `dyn trait` 虚表、泛型实例等内部表示不跨动态库边界；跨边界只暴露 `extern "C"` 或接口描述声明的符号。
- 目标不支持动态链接时，动态链接请求是 `LI-FFI-0010`；无全局分配器目标上的 GC/RC 跨 FFI 限制见 [04-memory.md](04-memory.zh-CN.md) §5。

### 3.9 审计与测试（REQ-FFI-18，原 §9）

- 编译器统计每个包的 `extern` 块、外部符号、`@export`、内联汇编与 `unsafe` FFI 调用数量，写入审计报告与构建来源证明。
- 每个 Tier 目标**必须**有 C ABI 符合性测试：参数分类、结构体传参/返回、可变参数、异常/展开边界、符号解析、端序与对齐；测试由自研后端直接生成原生二进制并在目标或等价执行环境中运行。

## 4. 流程

本章描述使用本规格的操作流程，不新增语义规则。

1. 校验 `extern`、ABI 与 `repr` 标注。
2. 计算布局与 ABI 符号名，检查 FFI 安全类型。
3. 生成外部接口绑定并检查调用约定与边界语义。
4. 完成链接、动态链接边界与审计记录。

- **REQ-FFI-40**：实现**必须**按上述流程顺序执行本规格；任一步失败不得产出被验收的构建产物。

## 5. 错误码

- **ERR-FFI-01**：本文列出的错误行为**必须**以 §5 所示或[错误码注册表](../diagnostics/codes.zh-CN.md)登记的稳定错误码报告；未登记错误码不得出现在发布构建中。

### 5.1 错误行为与诊断（ERR-FFI-01，原 §10）

| 错误码 | 触发条件（按本文条款） | 规范性条款 |
|---|---|---|
| `LI-FFI-0001` | 目标不支持的 ABI 名或调用约定 | §2 |
| `LI-FFI-0002` | 内部符号与外部符号冲突，或 `@link_name`/`@export` 名称在包内不唯一 | §3 |
| `LI-FFI-0003` | FFI 不安全类型直接出现在外部接口或按值跨边界传递 | §4 |
| `LI-FFI-0004` | 可变参数使用不符合 C 默认实参提升规则 | §4 |
| `LI-FFI-0005` | 未定长结构体用于 FFI | §4 |
| `LI-FFI-0006` | FFI 布局尺寸或对齐计算溢出 | §4 |
| `LI-FFI-0007` | `@repr(packed)` 字段引用产生未对齐引用 | §4 |
| `LI-FFI-0008` | 依赖包或外部库 ABI 版本不匹配，或接口描述哈希不匹配 | §6 |
| `LI-FFI-0009` | 未知内联汇编约束或寄存器分配不可满足 | §7 |
| `LI-FFI-0010` | 目标不支持动态链接，或跨 FFI 限制不满足 | §8 |
| `LI-FFI-0020` | 导出函数可能将 panic 或局部异常展开到 FFI 边界 | §5 |

## 6. 权限

本模块不定义运行时能力，也不新增权限种类。

FFI、内联汇编与动态链接是安全区之外的显式边界，不因本文条款获得额外文件或网络权限。

- **REQ-FFI-60**：本文条款不得被解释为授予文件、网络、进程或环境变量访问权限；权限授予、声明与强制以[权限模型](../permissions/README.zh-CN.md)为准。

## 7. 量化指标

| 指标 | 目标 | 测量方法 | 样本量 | 口径 | 回退条件 |
|---|---|---|---|---|---|
| 成对条款与标题 | 中英条款 ID 集合相等，标题深度序列一致 | 运行 §9 中的检查脚本 | 全量文档 | 精确计数，缺失即失败 | 任一不一致即门禁失败 |
| 错误码引用 | 正文引用的错误码均在注册表登记 | 运行 §9 中的检查脚本 | 全量错误码 | 精确计数 | 存在未登记码即门禁失败 |
| 性能阈值 | 本文不设数值性能阈值 | 由[基准规范](../benchmarks/README.zh-CN.md)的 `BENCH-*` 条款给出 | 按基准规范 | 按基准规范 | 未实测不得声称通过 |

- **BENCH-FFI-01**：本文条款数 14 条、契约小节 9 节，中英两侧数量**必须**相等；测量方法为 §9 的脚本计数，样本为全量文档，回退条件为计数不等即失败。

## 8. 兼容版本

- 本文档冻结于 M0（`spec_version: 0.1.0`，状态 `frozen`）；语义变更只能由新 edition 引入，并至少提前一个 edition 给出废弃警告。
- 错误码与错误行为在 1.0.0 前保持稳定；新增或改变错误码**必须**更新[错误码注册表](../diagnostics/codes.zh-CN.md)并保持中英成对。
- **REQ-FFI-80**：版本变化**必须**按[门禁规范](../gates/README.zh-CN.md)记录证据；未在目标矩阵声明的目标不得被声称为已支持。

## 9. 验收用例

| 用例 | 类型 | 测试 | 通过标准 |
|---|---|---|---|
| AC-FFI-01 | 自动化脚本 | 运行本节检查脚本比较中英两侧条款 ID、验收用例 ID 与标题深度序列 | 输出 `ok=True` |
| AC-FFI-02 | 明确测试项 | C ABI 布局与符号测试覆盖 §2–§5；内联汇编用例在 x86_64 目标上执行 | 用例全部通过，无未预期失败 |
| AC-FFI-03 | 自动化脚本 | 检查正文所有错误码均在注册表登记 | 未登记错误码 0 个 |

### 9.1 验证关注点

以下为从规范性条款导出的可测试检查项，属于验证建议，不新增要求；门禁要求以 [门禁规范](../gates/README.zh-CN.md) 为准。

| 验证领域 | 依据条款 | 验证方式（建议） |
|---|---|---|
| ABI 名称与可用性 | §2 | 对不支持的目标 ABI 名与错误大小写断言 `LI-FFI-0001`。 |
| 符号与链接名 | §3 | 检查导出/导入符号名、ASCII 约束、包内唯一性与冲突诊断 `LI-FFI-0002`。 |
| 布局与 FFI 类型 | §4 | 验证 `@repr(C)`、`@repr(li-stable)`、`@repr(packed)`、`@repr(transparent)` 布局及 `LI-FFI-0003` 至 `0007` 负向用例。 |
| 展开边界 | §5 | 构造会展开的导出函数，确认编译错误 `LI-FFI-0020`，或经 `catch_unwind`/`@abort_on_unwind` 满足边界。 |
| 接口描述与绑定生成 | §6 | 检查接口描述字段完整性、锁文件与来源证明记录、哈希不匹配拒绝 `LI-FFI-0008`。 |
| 内联汇编 | §7 | 验证未知约束与不可满足分配命中 `LI-FFI-0009`，clobber 与约束显式声明。 |
| 动态链接 | §8 | 验证默认静态产物；显式动态链接进入锁文件与来源证明；不支持目标命中 `LI-FFI-0010`。 |
| C ABI 符合性 | §9 | 按 Tier 目标运行参数分类、结构体传参/返回、可变参数、展开边界、符号解析、端序与对齐测试。 |

### 9.2 验收检查脚本

```sh
python3 - <<'PY'
import re, sys
en = open('docs/language/08-ffi.en.md', encoding='utf-8').read()
zh = open('docs/language/08-ffi.zh-CN.md', encoding='utf-8').read()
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
rc = 'REQ-FFI'
ac = 'AC-FFI'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 14
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
