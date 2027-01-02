---
title: 术语表
document_id: LI-SPEC-GLOSSARY-001
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: zh-CN
---

# 术语表

简体中文 | [English](README.md)

## 1. 目的与非目标

本表是 li 文档体系术语的基准。它为每个核心概念指定唯一的中文规范名、英文规范名与定义，使规范、实现说明、测试与诊断在引用同一概念时使用一致的措辞。

- **范围内**：术语的规范名称与定义；RFC 2119 规范用语约定（§2.1）；表格布局与成对行规则（§3）；变更控制（§4）；结构检查与验收用例（§6–§8）。
- **非目标**：本文件不规定语法、类型规则、运行时行为、诊断码格式、权限执行方式或数值性能阈值；这些规则由 §2.2 所列模块负责。

- **REQ-GLOSSARY-01**：规范性规格、实现说明、测试与诊断**必须**使用 §3.2 中的术语名称与定义；其他文档与术语定义冲突时，以本表为准。
- **REQ-GLOSSARY-02**：本文件**不得**引入术语之外的规定；语法、运行时、诊断、权限与阈值规则归 §2.2 所列模块所有。

## 2. 规范性术语与引用

### 2.1 规范用语

本表与引用本表的规范使用 RFC 2119 用语：**必须**（MUST）表示绝对要求，**不得**（MUST NOT）表示绝对禁止，**应该**（SHOULD）表示可偏离但必须记录理由，**可以**（MAY）表示可选。术语“禁止项 / prohibited item / MUST NOT”对应的正是本约定中的绝对禁止行为。

- **REQ-GLOSSARY-03**：各规范中的要求关键词**必须**按本节定义的 RFC 2119 含义解释。

### 2.2 权威引用

| 模块 | 文档 | 负责的规则 |
|---|---|---|
| 语言 | [语言规范总览](../language/README.zh-CN.md) | 语法、类型、内存、并发、错误、泛型、FFI、数值、模块、条件编译 |
| 双语 | [双语规范](../bilingual/README.zh-CN.md) | 术语、诊断、文档与工具输出的成对语言呈现 |
| 诊断 | [诊断规范](../diagnostics/README.zh-CN.md)与[错误码注册表](../diagnostics/codes.zh-CN.md) | 诊断格式、稳定错误码登记、退出码 |
| 权限 | [权限模型](../permissions/README.zh-CN.md) | 能力、能力式权限、沙箱边界 |
| 清单 | [清单规范](../manifest/README.zh-CN.md) | `li.toml`、锁文件、包身份、权限声明 |
| 基准 | [基准规范](../benchmarks/README.zh-CN.md) | 数值阈值、测量方法、基准机、最低设备线 |
| 门禁 | [验收门禁](../gates/README.zh-CN.md) | 里程碑出口条件、交付物、证据格式 |
| 领域 | [领域覆盖](../domains/README.zh-CN.md) | 20 个总分类、库包分层、覆盖证据 |
| 标准库 | [标准库与 C 兼容层](../stdlib/README.zh-CN.md) | `core`/`alloc`/`std` 分层、C 与 POSIX 兼容层 |
| 目标 | [目标矩阵](../targets/README.zh-CN.md) | 目标分级、目标描述、交叉编译 |
| 链接器 | [链接器与目标格式](../linker/README.zh-CN.md) | LIOBJ1 目标格式、确定性链接、启动代码 |

- **REQ-GLOSSARY-04**：定义引用其他规则时，**必须**写明 §2.2 中的归属模块并链接到该模块文档；引用路径与错误码**必须**采用该模块的权威写法。

## 3. 术语表契约与规范术语

### 3.1 表格契约

- **列布局**：英文版使用 `English | 中文 | Definition`；中文版使用 `中文 | English | 定义`。
- **排序**：按英文术语字母升序排列；两版保持相同顺序，一版的第 *i* 行对应另一版的第 *i* 行。
- **字面名称**：`repr(C)`、`repr(li-stable)`、`unsafe`、`li.toml` 等等宽标识符表示字面语法、属性或 API 名称，不翻译。
- **等价要求**：成对定义不要求逐词直译，但**必须**覆盖相同范围与义务。

- **REQ-GLOSSARY-05**：每行**必须**恰为上述顺序的三列；两版**必须**行数相同、顺序一致，每个成对行的中英文术语**必须**相同。
- **REQ-GLOSSARY-06**：等宽标识符、属性名、API 名与路径片段**不得**翻译。
- **REQ-GLOSSARY-07**：在其他文档首次使用某术语时，**必须**同时给出另一语言的名称（`AGENTS.md` §4）；同一文档后续出现**可以**只使用一种语言。
- **REQ-GLOSSARY-08**：定义涉及数值目标时，**必须**把数值与测量方法交给所引用的基准模块 BENCH 条款；本表**不得**单列数值阈值。

### 3.2 规范术语表

| 中文 | English | 定义 |
|---|---|---|
| 对齐 | alignment | 类型或字段地址必须满足的模约束。 |
| 分配器 | allocator | 提供内存分配与释放的组件；全局分配器可替换，容器接受显式分配器参数。 |
| 只追加不删 | append-only | 笔记、分类表等历史记录只增不删的规则。 |
| 区域 | arena | 生命周期绑定作用域、批量释放的显式内存模式与分配器。 |
| 原子类型 | atomic type | 提供显式内存顺序（seq_cst、acquire-release、relaxed）的并发基础类型。 |
| 后端 | backend | 将 IR 降低为目标代码并完成指令选择、寄存器分配与目标格式生成的组件。 |
| 构建扩展 | build extension | 受控、沙箱化的构建插件；在非虚拟机的沙箱中执行，权限显式授予并进入审计。 |
| 优化档位 | build profile | `debug`、`release`、`aggressive`；默认 `release`；档位与优化选项进入锁文件与构建来源证明。 |
| 构建来源证明 | build provenance | 记录源码、工具链、选项、沙箱策略、权限授予、unsafe 统计与产物哈希的可验证记录。 |
| 解释器 / 字节码 | interpreter / bytecode | M3 的自研 IR 解释器与内部编码，仅作开发期语义冒烟与测试工具；不进入交付运行时，不构成 VM，不作为脚本或 REPL 的交付执行方式。 |
| 禁止虚拟机 | no virtual machine | li 不提供 VM 运行时、不交付字节码、不以 VM 作沙箱或验收环境；全部程序由自研后端直接编译为原生二进制。 |
| 能力 | capability | 对文件、网络、进程、环境变量、系统调用、编译期 IO 等资源的显式授权单位。 |
| 能力式权限 | capability-based permissions | 默认拒绝、逐项显式授予的权限模型，详见[权限模型](../permissions/README.zh-CN.md)。 |
| 一致性规则 | coherence rules | 防止冲突 trait 实现的严格规则；不做接口继承，以组合与约束替代。 |
| 冷编译 | cold compile | 清空项目构建缓存后从源码到产物的完整编译；随工具链分发的预编译标准库不计入项目缓存。 |
| 约束求解 | constraint solving | trait 与泛型约束的求解过程，结果进入查询缓存。 |
| 内容寻址 | content addressing | 以内容哈希寻址并校验缓存条目、包与产物的方式。 |
| 交叉编译 | cross-compilation | 在一种主机平台上生成另一目标平台的可执行文件或库；单平台必须可交叉编译全部 Tier 目标。 |
| 数据竞争 | data race | 两个线程对同一内存位置的无同步并发访问且至少一个为写；安全区静态禁止。 |
| 声明式构建描述 | declarative build description | 由 `li.toml` 导出的标准构建描述，可被外部构建系统调用，也可调用外部工具处理跨语言依赖。 |
| 宏（声明式） | declarative macro | 核心语言的一等宏能力，基于语法规则展开。 |
| 交付物 | deliverable | 某个里程碑出口门禁要求的可验证产出。 |
| 诊断模板 | diagnostic template | 中英同一源生成的诊断文案模板，带稳定错误码与结构化数据。 |
| 文档注释 | doc comment | 结构化文档注释；中英从同一源生成，示例由测试框架提取验证。 |
| 领域 | domain | 应用与系统领域；li 覆盖 20 个版本化总分类及其子分类。 |
| 双权威 | dual authoritative | 中英文档均为正式权威，从同一源生成，缺任一语言视为缺陷。 |
| 动态分发 | dynamic dispatch | 通过显式标注的 trait 对象在运行时选择实现；不隐式装箱。 |
| 动态链接 | dynamic linking | 运行时解析外部符号的链接方式；li 默认静态自包含，动态链接必须显式开启。 |
| 版本世代 | edition | 隔离破坏性语法/语义变更的版本通道；按需发布，至少提前一个 edition 给出废弃警告。 |
| 端序 | endianness | 多字节值的字节排列顺序；属于目标配置的一部分。 |
| 入口 | entry | 按目标分层的程序入口：`main`、`bare`、`task`、`script`（`@entry(kind)` 标注），语义统一。 |
| 错误码 | error code | 跨版本稳定的诊断标识符，格式与登记见[诊断规范](../diagnostics/README.zh-CN.md)与[错误码注册表](../diagnostics/codes.zh-CN.md)。 |
| 执行器 | executor | `async` 运行时的调度组件；属于标准库可选部分，可替换，无 async 程序不链接。 |
| 显式分配器参数 | explicit allocator parameter | 集合与容器 API 显式接收分配器参数的机制。 |
| 显式布局 | explicit layout | 通过 `repr(C)` 或 `repr(li-stable)` 强制字段顺序、对齐、打包与判别布局。 |
| 外部接口描述 | external interface description | 面向 FFI、汇编与动态链接边界的显式契约，含稳定 ASCII 符号名、ABI 版本与布局描述。 |
| 外存临时文件 | external temporary files | 流式前端与分块 IR 在内存压力下溢写到磁盘的中间数据。 |
| 正式门禁 | formal gate | 在 4 核/8GB 基准机上直接执行、决定里程碑是否通过的验收项。 |
| 全量双语 | full bilingualism | 中英两套拼写、API、错误、文档与工具输出完全对等；混写合法；共享 AST/IR。 |
| 全领域覆盖矩阵 | full-domain coverage matrix | 列出全部总分类、子分类与验证方式的矩阵；每个 M 出口都跑其冒烟验收。 |
| 模糊测试目标 | fuzz target | 接收任意输入以寻找崩溃或诊断缺陷的被测入口；属于不受信任代码，在非虚拟机沙箱中运行。 |
| 几何平均 | geometric mean | 性能汇总方式；运行速度以同机、同输入、同线程、同优化等级下的几何平均判定。 |
| 字素簇 | grapheme cluster | 用户感知的字符单位；通过显式 API 访问，不与字节索引混同。 |
| 基准机 | benchmark host | 规格为 4 核 / 8GB 的主机，用于 M5 与 M10 正式性能、编译速度与内存验收；配置与测量规则见[基准规范](../benchmarks/README.zh-CN.md)。 |
| 同形异义 | homoglyph / confusable | NFC 后视觉相同或相近的不同码点序列；触发 lint 警告而非硬错误。 |
| 宿主平台 | host platform | 运行编译器的平台，与目标平台相对。 |
| 增量编译 | incremental compile | 复用上次编译的查询结果、只重算受影响部分；目标阈值与测量方法见[基准规范](../benchmarks/README.zh-CN.md)。 |
| 可插拔索引 | pluggable index | 可替换的包索引实现；包名只在索引命名空间内有效。 |
| 内部可变性 | interior mutability | 通过显式、可审计的安全抽象在共享引用下修改数据的机制。 |
| 布局描述 | layout description | 记录类型尺寸、对齐、字段偏移与端序的机器可读描述，进入外部接口描述、锁文件与构建来源证明。 |
| 生命周期 | lifetime | 引用有效性的静态区间；由借用检查器验证，省略规则安全等价。 |
| 生命周期省略 | lifetime elision | 编译器按显式规则补全生命周期参数，不改变借用检查的严格性。 |
| 清单 | manifest | `li.toml`：声明式包元数据、依赖、构建档位、目标、特性、权限与导出接口，不内嵌任意构建脚本。 |
| 主版本 / 次版本 / 补丁 | MAJOR.MINOR.PATCH | 语义化版本号；M0–M9 对应 0.1.0–0.10.0，M10 发布 1.0.0。 |
| 中等依赖树 | medium dependency tree | 100 万行 / 500–1000 包基准中的依赖形态，深度与分支数在 M0 基准清单中冻结。 |
| 最小运行时 | minimal runtime | 原生二进制启动与基础服务所需的最小自研运行支持，无 GC、无隐式构造函数。 |
| 最低设备线 | minimum device line | 1 核 / 512MB 设备；验证不 OOM、可降级、分配失败可恢复；验证方法见[基准规范](../benchmarks/README.zh-CN.md)。 |
| 模块 | module | 默认由目录自动形成的命名空间单元；也可显式声明模块图。 |
| 模块初始化 | module initialization | 显式声明、按依赖图顺序执行、可审计、失败可传播的初始化逻辑；无隐式全局构造器。 |
| 单态化 | monomorphization | 对每个具体类型参数生成专用代码的泛型实现方式；li 默认采用。 |
| 命名空间 | namespace | 包名与符号的作用域限定；包名只在索引命名空间内有效。 |
| 非默认内存模式 | non-default memory mode | GC、RC、arena、手动四种显式可选模式；默认禁用，跨模式边界必须显式转换。 |
| 官方库 | official library | 位于 `libs/<总分类>/<子分类>/<包名>/`、由 li 编写并随项目维护的库。 |
| 孤儿规则 | orphan rule | trait 一致性规则：实现必须位于定义 trait 或定义类型的包内。 |
| 包 | package | 一个 `li.toml` 声明的源码与元数据单元，是依赖解析与发布的最小单位。 |
| 终止 | panic | 检测到不可继续的不变量破坏时的受控失败；默认 `panic=abort`，零展开运行时。 |
| 部分求值 | partial evaluation | 对已知输入在编译期求值并特化程序的能力，受步数与内存上限约束。 |
| 峰值内存上限 | peak memory cap | 可配置的编译进程内存上限；超限时切换低内存模式而非 OOM。 |
| 平台抽象层 | platform abstraction layer | `std` 中对 OS、线程、时间、文件、网络等平台服务的统一抽象；系统调用抽象层位于其下。 |
| 插件 | plugin | 以稳定 ABI 动态加载的扩展；在非虚拟机沙箱中运行并受能力权限约束。 |
| 预编译标准库 | precompiled standard library | 随工具链分发的标准库编译产物，不计入项目构建缓存清理。 |
| 过程宏 | procedural macro | 显式可选层，默认不启用；必须沙箱化、在非虚拟机沙箱中执行、可审计，不进入核心编译路径。 |
| 禁止项 | prohibited item / MUST NOT | 规范中绝对不允许的行为。 |
| 查询缓存键 | query cache key | 查询式编译器缓存一次查询结果所用的键，包含源码、选项、目标配置、跨包内联设置等全部输入。 |
| 查询式增量编译 | query-based incremental compilation | 以“查询—结果”为单位缓存与复用的编译组织方式；前端、后端、LSP、格式化与 lint 共用同一引擎。 |
| 分配失败可恢复 | recoverable allocation failure | 分配失败时返回错误并能继续诊断或降级的性质，不直接 abort（显式可失败 API 路径）。 |
| 仓库（包仓库） | registry / repository | 由索引与内容存储组成的包分发设施；li 默认无中心仓库。 |
| 远程缓存 / 远程执行 | remote caching / remote execution | 可插拔扩展，默认关闭，不阻塞 M9。 |
| `repr(C)` | `repr(C)` | 与 C ABI 兼容的显式布局标注。 |
| `repr(li-stable)` | `repr(li-stable)` | li 定义的跨版本稳定布局标注，用于 FFI、汇编与稳定 ABI 边界。 |
| 运行时 | runtime | 程序运行所需的支持代码；核心语言零运行时，标准库运行时按目标与功能可选。 |
| 运行时 CPU 特性多版本调度 | runtime CPU feature multiversioning | 对标准库与热点代码按运行时 CPU 特性分派；可禁用，裸机/实时默认禁用。 |
| 运行时类型信息 | runtime type information | 默认不生成的静态类型信息（RTTI）；显式标注、按需生成、可裁剪并纳入审计。 |
| 安全区 | safe region / safe subset | 通过所有权、借用、类型与 Send/Sync 检查保证无 UB 的默认语言子集。 |
| 自研 | self-built | 由本项目从零实现、不引入现有实现代码或第三方运行时的组件。 |
| 自包含 | self-contained | 默认生成的静态单文件原生二进制，不依赖外部动态库（系统调用除外）。 |
| 自举 | self-hosting | 用 li 自身实现 li 编译器的状态；默认不做，由项目负责人届时决定。 |
| 语义冒烟 | semantic smoke | 每个 M 出口对全领域覆盖矩阵中所有条目执行的最小语义验证集合。 |
| 源 ID | source ID | 包来源的稳定标识，用于跨索引区分同名包；本地路径与 Git 源同样必须有。 |
| 标准库分层 | standard library layers | `core`（无 OS、无分配）、`alloc`（分配器）、`std`（平台抽象与基础服务、可选异步运行时）；POSIX/C 兼容层独立。 |
| 独立汇编 | standalone assembly | 单独的汇编源文件，由自研汇编器解析并参与链接。 |
| 浮点严格模式 | strict IEEE 754 mode | 默认浮点语义，不允许改变结果的代数重排；fast-math 必须显式标注。 |
| 字符串 | string | 唯一标准文本类型，UTF-8，默认按字节索引且做边界检查；字符、字素与规范化通过显式 API。 |
| 结构化诊断数据 | structured diagnostic data | 诊断的机器可读负载：稳定错误码、位置、相关代码、修复建议、文档链接。 |
| 子分类 | subcategory | 总分类下的二级分类；第一版清单在 M8 前冻结。 |
| 系统调用抽象层 | syscall abstraction layer | 自研统一系统调用接口，零开销内联；POSIX/C 兼容层建立在其上，不反向依赖系统 libc。 |
| 目标三元组 | target triple | `<arch>-<vendor>-<os>-<abi>` 形式的目标标识（可含环境变体），是 Tier 矩阵索引键。 |
| 总分类 | top-level category | `libs/` 下的 20 个版本化分类之一。 |
| 统一 AST/IR | unified AST/IR | 中英两种拼写与所有前端共享的同一抽象语法树与中间表示。 |
| unsafe | unsafe | 显式标注的块或函数：只放宽相应检查，不关闭所有权语义，必须可审计、可统计。 |
| 不受信任代码 | untrusted code | 未经显式信任的代码：过程宏、构建扩展、包钩子、脚本、被测程序、插件与模糊测试目标；一律在非虚拟机的能力沙箱中执行。 |
| 展开 | unwinding | panic/异常沿调用栈传播并运行析构的机制；默认关闭，显式启用后进入构建档位与锁文件。 |
| 版本化稳定符号修饰 | versioned stable name mangling | 规范定义、跨平台稳定、不依赖宿主平台约定的内部符号命名规则。 |
| 零开销 | zero-cost | 抽象不引入运行时开销，或在不需要时被完全消除。 |

## 4. 变更流程

1. 确定受影响的术语行及所有引用它们的文档。
2. 判断变更是否触及原始定案的硬约束（`AGENTS.md` R8）。若触及，停止编辑，记录为待确认事项，等项目负责人决定后再改。
3. 未触及时，在同一提交中修改中英文两版，保持行序、三列布局与成对对应关系。
4. 运行 §8 的验收用例；任何失败都阻止合并。

- **REQ-GLOSSARY-09**：术语名称或定义的变更**必须**在同一提交中同时更新中英文两版，并**必须**保持行序与成对对应。
- **REQ-GLOSSARY-10**：与原始定案硬约束冲突的变更**不得**擅自实施；在决定之前**必须**按 `AGENTS.md` R8 记录为待确认事项。
- **REQ-GLOSSARY-11**：违反 §3 或 §4 的情况**必须**使文档门禁失败并阻止合并。

## 5. 错误码与失败行为

- 本模块不定义 `LI-*` 诊断码，也不定义运行时失败条件。
- 结构违规（列数不对、行数或行序不一致、术语不配对、相对链接失效、出现禁用措辞、条款 ID 不成对）由仓库文档检查报告，并使检查器以非零状态退出。
- 诊断码语义、登记与退出码约定仍归诊断模块（§2.2）所有。

## 6. 量化检查与测量方法

本模块不定义性能、延迟或吞吐指标。下列检查是对术语表全文的精确计数比较：样本为两个文件的完整文本，测量与硬件无关，也不涉及统计重采样，因此 P50/P95/P99 分位数、置信区间与回退阈值均不适用。复现命令见 §8。若未来定义引用数值阈值，REQ-GLOSSARY-08 要求把该数值交给基准模块。

| 检查项 | 通过标准 | 测量方法 | 样本 | 硬件 |
|---|---|---|---|---|
| 术语行 | 每版 104 行；每个成对行的中英文术语名一致 | AC-GLOSSARY-01 输出 `rows=104/104` | 两个文件的 §3.2 完整表格 | 与硬件无关 |
| 条款 ID | 每版 11 个不同的 REQ-GLOSSARY 条款且集合一致 | AC-GLOSSARY-01 输出 `ids=11/11` | 两个完整文件 | 与硬件无关 |
| 禁用措辞 | 保留的中英文措辞清单命中 0 次 | AC-GLOSSARY-02 测试项（仓库措辞门禁） | 两个完整文件 | 与硬件无关 |
| 链接与元数据 | 相对链接失效 0 条；成对文首字段相等；标题深度序列一致 | AC-GLOSSARY-03 与 AC-GLOSSARY-04 测试项 | 两个完整文件 | 与硬件无关 |

## 7. 兼容性与版本策略

- `document_id` `LI-SPEC-GLOSSARY-001` 在历次编辑中保持稳定，用于在文件路径或语言版本变化后仍唯一标识本文件；除 `title` 与 `language` 外，成对文首字段**必须**保持相等。
- 英文术语是其他规范引用术语时的稳定查找键。重命名或删除术语按 §4 执行，并在同一变更中更新所有引用文档。
- 术语中引用的数值由引用模块负责维护与定版；本表不保留可能漂移的独立副本。
- 本版的规范状态、里程碑与规范版本记录在文首元数据中；历史版本以取代方式处理，不静默改写。

## 8. 验收用例

| 用例 | 类型 | 测试 | 通过标准 |
|---|---|---|---|
| AC-GLOSSARY-01 | 可执行命令 | 运行下方一致性脚本 | 输出 `rows=104/104 ids=11/11 ok=True` 且退出码为 0 |
| AC-GLOSSARY-02 | 明确测试项 | 用仓库保留措辞门禁扫描两份文件 | 0 处命中 |
| AC-GLOSSARY-03 | 明确测试项 | 比较除 `title`/`language` 外的成对文首字段，并比较两文件的标题深度序列 | 0 处不一致，每文件 13 个标题且深度序列相等 |
| AC-GLOSSARY-04 | 明确测试项 | 在仓库目录中解析两文件的全部相对 Markdown 链接 | 失效链接 0 条 |

```sh
python3 - <<'PY'
import re, sys
en = open('docs/glossary/README.md', encoding='utf-8').read()
zh = open('docs/glossary/README.zh-CN.md', encoding='utf-8').read()
def table(text, header):
    lines = text.splitlines()
    i = lines.index(header)
    rows = []
    for line in lines[i + 2:]:
        if not line.startswith('|'):
            break
        rows.append([c.strip() for c in line.strip('|').split('|')])
    return rows
en_rows = table(en, '| English | 中文 | Definition |')
zh_rows = table(zh, '| 中文 | English | 定义 |')
ids_en = sorted(set(re.findall(r'REQ-GLOSSARY-\d+', en)))
ids_zh = sorted(set(re.findall(r'REQ-GLOSSARY-\d+', zh)))
ok = (len(en_rows) == len(zh_rows) == 104
      and all(len(r) == 3 for r in en_rows + zh_rows)
      and all(a[0] == b[1] and a[1] == b[0] for a, b in zip(en_rows, zh_rows))
      and ids_en == ids_zh and len(ids_en) == 11)
print(f'rows={len(en_rows)}/{len(zh_rows)} ids={len(ids_en)}/{len(ids_zh)} ok={ok}')
sys.exit(0 if ok else 1)
PY
```

