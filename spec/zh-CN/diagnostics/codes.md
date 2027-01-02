---
title: 错误码注册表
document_id: LI-SPEC-DIAG-002
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: zh-CN
---

# 错误码注册表

## 摘要

本文件是 li 稳定错误码的权威注册表，登记每个 `LI-<CAT>-<NNNN>` 错误码及其含义，并规定错误码格式、冻结规则与变更控制。诊断行为与结构化字段契约见 [`README.md`](README.md)。

## 1. 范围、非目标与读者

### 1.1 范围

- 定义错误码格式与冻结规则。
- 登记规范正文引用的全部稳定错误码，以及 M1 试点实现产生的稳定诊断码。
- 约束后续里程碑新增错误码的登记范围（中英文注册表、消息目录与测试）。

### 1.2 非目标

- 本注册表不规定诊断的呈现措辞、位置算法或排序规则；这些内容由 [`README.md`](README.md) 规定。
- 本注册表不表示已列出的每个错误码都已在当前实现中产生或通过验收；登记里程碑与实现覆盖范围分别记录。

### 1.3 读者

面向编译器与工具链实现者、诊断消息目录与测试维护者、规范评审者与验收审计人员。本文件使用 RFC 2119 用语（**必须 / MUST**、**不得 / MUST NOT**、**应该 / SHOULD**、**可以 / MAY**）。

## 2. 格式、冻结与变更控制

- 错误码格式固定为 `LI-<CAT>-<NNNN>`（`<CAT>` 为大写 ASCII 类别，`<NNNN>` 为 4 位十进制编号）；错误码一经冻结**不得**复用或改变含义。
- 本表是 M0 冻结的注册表。后续里程碑新增错误码**必须**同时在本表与英文表登记，并更新诊断目录与测试。
- 表中同时记录 M1 试点实现产生的稳定诊断码；实现支持范围不代表规范对应里程碑的完整能力已验收。
- 改变已冻结错误码的含义**必须**走规范变更并记录于 `笔记.md`（`AGENTS.md` R8 与 [`README.md`](README.md) §5.3）。
- 类别前缀的规范范围由 [`README.md`](README.md) §2.2 定义；本表是错误码条目的唯一登记处。`LI-LEX-0099` 为词法错误码范围上界，保留且不对应单一错误。

## 3. 类别前缀索引

| 前缀 | 中文范围 | English scope |
|---|---|---|
| `LI-ARITH` | 类型层算术或转换 | Type-level arithmetic or conversion |
| `LI-ATTR` | 属性 | Attributes |
| `LI-BILINGUAL` | 双语别名与文档 | Bilingual aliases and documentation |
| `LI-BORROW` | 借用与生命周期 | Borrows and lifetimes |
| `LI-CFG` | 条件编译与特性 | Conditional compilation and features |
| `LI-CONC` | 并发与原子 | Concurrency and atomics |
| `LI-CTFE` | 编译期求值 | Compile-time evaluation |
| `LI-ENC` | 文本编码 | Text encoding |
| `LI-ERR` | 异常与抛错 | Exceptions and throwing |
| `LI-FFI` | FFI 与 ABI | FFI and ABI |
| `LI-LEX` | 词法分析 | Lexical analysis |
| `LI-LINT` | lint 警告 | Lint warnings |
| `LI-MACRO` | 声明式宏 | Declarative macros |
| `LI-MEM` | 分配器与内存 | Allocator and memory |
| `LI-MOD` | 模块与入口 | Modules and entry points |
| `LI-NAME` | 名字解析 | Name resolution |
| `LI-OWN` | 所有权 | Ownership |
| `LI-PANIC` | 运行时 panic | Runtime panic |
| `LI-PARSE` | 语法分析 | Syntax analysis |
| `LI-PROC` | 过程宏 | Procedural macros |
| `LI-REFL` | 反射与类型元数据 | Reflection and type metadata |
| `LI-SERDE` | 序列化与反序列化 | Serialization and deserialization |
| `LI-TARGET` | 目标配置 | Target configuration |
| `LI-TRAIT` | trait 实现 | Trait implementations |
| `LI-TYPE` | 类型检查 | Type checking |
| `LI-VIS` | 可见性 | Visibility |
| `LI-MANIFEST` | 清单 | Manifest |
| `LI-PERM` | 权限 | Permissions |
| `LI-LOCK` | 锁文件 | Lockfile |
| `LI-UNSAFE` | `unsafe` 边界 | `unsafe` boundary |

## 4. 注册表

| 错误码 | 中文含义 |
|---|---|
| `LI-ARITH-0001` | 类型层算术或转换错误 |
| `LI-ATTR-0001` | 未知属性 |
| `LI-ATTR-0002` | 属性参数非法 |
| `LI-ATTR-0003` | 属性出现在不允许的位置 |
| `LI-BILINGUAL-0001` | 别名声明的名字冲突或非法 |
| `LI-BILINGUAL-0002` | 发布 API 缺少另一语言别名 |
| `LI-BILINGUAL-0003` | 在实现成员上声明别名 |
| `LI-BILINGUAL-0004` | 公开文档缺少中文或 English 段 |
| `LI-BILINGUAL-0005` | 公开 `unsafe` API 缺少双语安全契约 |
| `LI-BORROW-0010` | 借用规则违反（同时存在冲突的可变/共享借用） |
| `LI-BORROW-0011` | 生命周期不满足或引用悬垂 |
| `LI-CFG-0001` | 未知谓词、非法参数或未知目标特性 |
| `LI-CFG-0002` | 使用或启用未声明的包特性 |
| `LI-CFG-0003` | 用户包重定义保留特性名 |
| `LI-CFG-0004` | 目标三元组不存在或目标描述缺失/摘要不匹配 |
| `LI-CONC-0001` | 目标不支持所请求宽度的原子类型 |
| `LI-CONC-0002` | 原子内存顺序与操作不匹配 |
| `LI-CONC-0003` | 比较交换的失败顺序强于成功顺序或为 Release 类 |
| `LI-CTFE-0001` | 编译期求值超过步数、内存或递归上限 |
| `LI-CTFE-0002` | 编译期求值执行禁止操作 |
| `LI-CTFE-0003` | 编译期求值读取未初始化内存、越界或无效值 |
| `LI-CTFE-0004` | 编译期求值构造非法 `bool`/`char` 编码等无效值 |
| `LI-ENC-0001` | 文本编码错误（UTF-8 或内部 NUL） |
| `LI-ERR-0001` | 在未启用异常支持时使用异常语法 |
| `LI-FFI-0001` | 目标不支持的 ABI 名或调用约定 |
| `LI-FFI-0002` | 内部符号与外部符号或 `@link_name`/`@export` 冲突 |
| `LI-FFI-0003` | FFI 不安全类型直接出现在外部接口 |
| `LI-FFI-0004` | 可变参数提升或使用不符合 ABI 规则 |
| `LI-FFI-0005` | 未定长结构体用于 FFI |
| `LI-FFI-0006` | FFI 布局尺寸或对齐计算溢出 |
| `LI-FFI-0007` | 打包字段产生未对齐引用 |
| `LI-FFI-0008` | ABI 版本或接口描述哈希不匹配 |
| `LI-FFI-0009` | 未知内联汇编约束或寄存器分配不可满足 |
| `LI-FFI-0010` | 动态链接/GC/RC 跨 FFI 限制不满足 |
| `LI-FFI-0020` | panic 或异常可能跨 FFI 边界展开 |
| `LI-LEX-0001` | 非法 UTF-8 序列 |
| `LI-LEX-0002` | 非法字符（含非首行 BOM、非脚本首行 shebang、宏外 `$` 之外的非法字符） |
| `LI-LEX-0003` | 未闭合的块注释 |
| `LI-LEX-0004` | 未闭合的字符串、字符或原始字符串字面量 |
| `LI-LEX-0005` | 畸形数字字面量（前导零、下划线位置、未知后缀） |
| `LI-LEX-0006` | 非法字符/字节字面量（空、多个标量、非 ASCII 字节） |
| `LI-LEX-0007` | 非法转义序列（`\x`/`\u{...}` 越界、C 字符串 NUL 等） |
| `LI-LEX-0008` | `$` 出现在宏定义与宏转写之外 |
| `LI-LEX-0099` | 词法错误码范围上界（保留，不对应单一错误） |
| `LI-LINT-0001` | 同形异义标识符警告 |
| `LI-LINT-0002` | 不可达模式臂警告 |
| `LI-LINT-0003` | 未使用导入警告 |
| `LI-LINT-0004` | 未使用局部变量警告（M8 注册） |
| `LI-LINT-0005` | 不可达语句警告（M8 注册） |
| `LI-MACRO-0001` | 声明式宏语法错误或未知宏 |
| `LI-MACRO-0002` | 宏展开不匹配、递归超限或卫生性错误 |
| `LI-MACRO-0004` | 宏调用出现在 0.1.0 允许的表达式位置之外 |
| `LI-MEM-0001` | 不可失败分配失败，触发中止并输出诊断 |
| `LI-MEM-0020` | 无全局分配器目标上使用了不可失败分配 API |
| `LI-MOD-0001` | 找不到外部模块或候选不唯一 |
| `LI-MOD-0002` | 模块重复声明 |
| `LI-MOD-0003` | 同一模块声明多个 `init` |
| `LI-MOD-0004` | 模块 `init` 依赖成环 |
| `LI-MOD-0005` | 可执行目标缺少入口函数 |
| `LI-MOD-0006` | 可执行目标存在多个入口函数 |
| `LI-MOD-0007` | 库目标声明入口或使用了不支持的入口种类 |
| `LI-MOD-0008` | 显式调用入口函数 |
| `LI-MOD-0009` | 入口签名不符合入口种类要求 |
| `LI-NAME-0001` | 未声明名称或非法路径（如根模块使用 `super`） |
| `LI-NAME-0002` | 两个通配导入同名冲突 |
| `LI-NAME-0003` | 显式导入与现有名称冲突 |
| `LI-NAME-0004` | 同命名空间重复定义项 |
| `LI-NAME-0005` | 包别名与当前包名或保留名冲突 |
| `LI-OWN-0001` | 写入不可变变量或不可变绑定 |
| `LI-OWN-0002` | 部分移动实现 `Drop` 的类型 |
| `LI-OWN-0003` | 直接调用 `Drop::drop` |
| `LI-PANIC-0001` | 算术溢出 panic |
| `LI-PANIC-0002` | 整数除零或 `MIN % -1` panic |
| `LI-PANIC-0003` | 负移位量 panic |
| `LI-PANIC-0004` | 字符串/切片索引越界 panic |
| `LI-PANIC-0005` | 切片边界顺序或字符边界非法 panic |
| `LI-PARSE-0001` | 缺少期望的记号 |
| `LI-PARSE-0002` | 缺少表达式或出现空语句 |
| `LI-PARSE-0003` | 缺少名称或显式可见性 |
| `LI-PARSE-0004` | 缺少分号 |
| `LI-PARSE-0005` | 整数字面量溢出 64 位 |
| `LI-PARSE-0006` | 属性语法错误 |
| `LI-PARSE-0007` | M1 试点不支持的属性 |
| `LI-PARSE-0008` | 可见性参数非法（应为 `pkg` 或 `super`） |
| `LI-PARSE-0009` | M1 试点不支持的项种类 |
| `LI-PARSE-0010` | M1 试点不支持的类型 |
| `LI-PARSE-0011` | M1 试点不支持的 `else if` |
| `LI-PARSE-0012` | M1 试点不支持的泛型或 `where` 子句 |
| `LI-PARSE-0013` | M1 试点不支持修饰符、`throws` 或无函数体声明 |
| `LI-PROC-0001` | 过程宏协议版本不兼容 |
| `LI-PROC-0002` | 不确定过程宏试图命中缓存 |
| `LI-PROC-0003` | 过程宏崩溃、超时、协议错误或返回无效记号流 |
| `LI-REFL-0001` | 反射或类型元数据使用违反限制 |
| `LI-SERDE-0001` | 为不支持的类型派生/实现序列化 |
| `LI-SERDE-0002` | 反序列化输入超过深度、数量、长度或字节上限 |
| `LI-SERDE-0003` | 反序列化产生无效不变量值 |
| `LI-TARGET-0003` | 目标强制 `panic=abort` 但配置要求展开 |
| `LI-TRAIT-0001` | 违反孤儿规则 |
| `LI-TRAIT-0002` | trait impl 重叠 |
| `LI-TYPE-0001` | 类型不匹配 |
| `LI-TYPE-0002` | 函数调用实参数量或类型不匹配 |
| `LI-TYPE-0003` | 函数可能未返回值即结束 |
| `LI-TYPE-0004` | 赋值目标不是变量 |
| `LI-TYPE-0005` | 局部变量数量超过试点上限 |
| `LI-TYPE-0006` | `break`/`continue` 出现在循环之外 |
| `LI-TYPE-0010` | 字面量超出目标类型表示范围 |
| `LI-TYPE-0011` | 整数与布尔类型混用或缺少类型标注 |
| `LI-TYPE-0020` | 类型无法唯一确定 |
| `LI-TYPE-0021` | `_` 出现在禁止的签名或字段位置 |
| `LI-TYPE-0030` | 约束求解歧义（多个候选 impl） |
| `LI-TYPE-0031` | 约束无候选 impl |
| `LI-TYPE-0040` | 违反 `dyn Trait` 对象安全规则 |
| `LI-TYPE-0050` | `match` 非穷尽 |
| `LI-TYPE-0060` | 类型不良构（生命周期、约束、`Sized` 等） |
| `LI-TYPE-0061` | 整数不得 `as` 为 `bool` |
| `LI-TYPE-0062` | 目标不支持所请求的浮点类型 |
| `LI-TYPE-0063` | 在根命名空间重定义保留标准库类型名 |
| `LI-TYPE-0070` | 借用与所有权类型检查失败 |
| `LI-TYPE-0071` | trait 约束或关联类型不满足 |
| `LI-TYPE-0072` | 跨内存模式隐式转换（Gc/Rc/Arc 句柄） |
| `LI-VIS-0001` | 访问不可见项 |
| `LI-VIS-0002` | 访问不可见字段 |
| `LI-VIS-0003` | 再导出试图公开私有项 |
| `LI-MANIFEST-0001` | 清单 TOML 语法错误 |
| `LI-MANIFEST-0002` | 清单未知键或未知表 |
| `LI-MANIFEST-0003` | 清单取值或类型非法 |
| `LI-MANIFEST-0004` | 清单路径越界或目标文件缺失 |
| `LI-PERM-0001` | 权限被拒绝或能力未声明（M8 注册） |
| `LI-LOCK-0001` | 锁文件解析或版本错误（M9 注册） |
| `LI-LOCK-0002` | 锁文件与清单不一致（M9 注册） |
| `LI-LOCK-0003` | 校验和、签名或目标描述哈希不匹配（M9 注册） |
| `LI-UNSAFE-0001` | 在 `unsafe` 块外解引用裸指针 |

## 5. 错误行为与登记说明

- 稳定诊断**必须**使用本表登记的已冻结错误码；未登记码**不得**出现在发布构建中（见 [`README.md`](README.md) §2.1）。
- 修改诊断措辞**不得**改变错误码；改变错误码含义**必须**走规范变更并记录于 `笔记.md`。
- 部分条目在对应能力实现前已预登记：`LI-PERM-*` 标注 M8 注册、`LI-LOCK-*` 标注 M9 注册；其行为要求分别见权限模型与锁文件规范。
- 实现支持范围不代表规范对应里程碑的完整能力已验收；验收以 `spec/gates/` 的门禁与证据为准。

## 6. 验证与符合性（非规范说明）

- 自检**应该**提取规范正文引用的全部 `LI-<CAT>-<NNNN>`，并核对每个错误码均出现在本表与英文表中。
- 中英文注册表**应该**具有相同的错误码集合与逐条对等的含义；链接检查**应该**确认中英文注册表互相可达。
- 新增错误码的变更**应该**同时包含：中英文注册表条目、消息目录的 `zh-CN` 与 `en` 文本、断言错误码的测试。
- 负向诊断测试**应该**断言稳定错误码与结构化字段，不断言本地化消息文本（见 [`README.md`](README.md) §2.1）。

## 7. 相关规范

- 诊断规范与错误行为：[`README.md`](README.md)
- 双语规范：[`spec/bilingual/README.md`](../bilingual/README.md)
- 清单与锁文件规范：[`spec/manifest/README.md`](../manifest/README.md)
- 权限模型：[`spec/permissions/README.md`](../permissions/README.md)
- 验收门禁：[`spec/gates/README.md`](../gates/README.md)
