---
title: li.toml 规范
document_id: LI-SPEC-MANIFEST-010
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: zh-CN
---

# `li.toml` 规范

## 摘要

本规范定义包清单（manifest）文件 `li.toml` 的语法子集、顶层与 `[package]` 字段、目标、依赖、特性、构建档位、权限声明、工作区与双语文档要求，以及对应的失败行为与错误码。清单与锁文件的共同约束见 [`README.md`](README.md)。

## 1. 范围、非目标与读者

### 1.1 范围

- 定义 `li.toml` 接受的 TOML 1.0 子集、键与路径规则、必填字段、各配置表及其错误码。
- 本规范使用 RFC 2119 用语（**必须 / MUST**、**不得 / MUST NOT**、**应该 / SHOULD**、**可以 / MAY**）；标注为“非规范说明”的段落不新增要求。

### 1.2 非目标

- 不定义锁文件格式与解析算法（见 [`lockfile.md`](lockfile.md)）。
- 不定义权限能力清单与沙箱实现（见 [`spec/permissions/README.md`](../permissions/README.md)）。
- 不定义目标三元组、目标特性与 `@cfg` 谓词的完整语义（见语言规格 11）。

### 1.3 读者

面向包作者、清单解析与依赖解析实现者、发布与审计工具实现者，以及规范评审人员。

### 1.4 术语

| 中文 | English | 含义 |
|---|---|---|
| 清单 | manifest | 包根的 `li.toml` 文件。 |
| 目标 | target | 包内声明的库、二进制或构建脚本构建对象。 |
| 依赖来源 | dependency source | `path`、`git` 或 `version` + `index` 三种互斥形式之一。 |
| 可选依赖 | optional dependency | 由 `optional = true` 声明、默认不启用的依赖。 |
| 特性 | feature | 加性布尔开关，可启用依赖、依赖特性或本地特性。 |
| 构建档位 | build profile | 优化、LTO、调试信息与 panic 策略等配置集合。 |
| 构建脚本 / 构建扩展 | build script / build extension | `build.li` 定义的受控构建扩展。 |
| 权限 | permission | 具名能力与参数约束，见 [`spec/permissions/README.md`](../permissions/README.md)。 |
| 工作区 | workspace | 由根清单聚合的成员包集合。 |

## 2. 语法

- `li.toml` 是 TOML 1.0 子集：表、内联表、数组、字符串（基本/字面量/多行）、整数、布尔；**不**支持日期时间与浮点配置值（出现即清单错误）。键名 ASCII snake_case；文件**必须** UTF-8、`LF` 换行。
- 未知表、未知键、重复键、类型不匹配、未知枚举值都是清单错误；错误码 `LI-MANIFEST-0001`（语法）、`LI-MANIFEST-0002`（未知键/表）、`LI-MANIFEST-0003`（取值非法）、`LI-MANIFEST-0004`（路径越界或目标缺失）。
- 值中可以引用工作区相对路径；**不得**出现绝对路径、`..` 越出包根或主机专属路径（`LI-MANIFEST-0004`）。

失败条件汇总见 §10。

## 3. 顶层与 `[package]`

```toml
manifest-version = 1
edition = "2026"

[package]
name = "example"
version = "0.1.0"
license = "Apache-2.0 OR MIT"
description = "Example package"
authors = ["Example <dev@example.invalid>"]
repository = "https://example.invalid/example"
description-zh = "示例包"          # 中文描述（可选，与 description 成对推荐）
keywords = ["example"]
categories = ["tooling"]
```

- 必填：`name`、`version`、`edition`、`license`。`name` 匹配 `[a-z][a-z0-9_-]*`（1–64）；`version` 为 SemVer；`license` 为 SPDX 表达式。
- `manifest-version` 当前为 `1`；`edition` 当前为 `"2026"`。
- `description` 与 `description-zh` 同时提供时用于双语文档与索引；公开包推荐同时提供。

## 4. 目标

```toml
[lib]
name = "example"
path = "src/lib.li"
crate-type = ["rlib"]

[[bin]]
name = "example-cli"
path = "src/main.li"

[build]
script = "build.li"
```

- `[lib]` 至多一个，路径默认 `src/lib.li`；`crate-type` 允许 `rlib`、`staticlib`、`cdylib`；`proc-macro = true` 时仅允许 `proc-macro` 类型且源码为过程宏。
- `[[bin]]` 可多个；路径默认 `src/main.li`；`name` 唯一且合法。
- `[build]` 可选，`script` 指向包内 `build.li`；构建扩展的运行受权限约束并在非虚拟机沙箱中执行。未声明 `[permissions.build]` 时脚本**不得**进行任何 IO 或进程创建。

## 5. 依赖

```toml
[dependencies]
math = { path = "../math", features = ["simd"] }
codec = { version = "^1.2", index = "company", optional = true, default-features = false }
net = { git = "https://example.invalid/net", rev = "0123456789abcdef0123456789abcdef01234567" }

[dev-dependencies]
harness = { path = "../harness" }

[target.'cfg(unix)'.dependencies]
posix = { version = "0.3", index = "default" }
```

- 来源形式互斥：`path`、`git`（**必须**锁定 `rev` 为完整提交哈希，或 `tag` 解析后写入锁文件）、`version` + `index`（内容寻址索引）。
- 可选键：`package`（改名依赖）、`features`（加性特性）、`default-features`（布尔）、`optional`（布尔）、`index`、`rev`/`tag`/`branch`（Git 不推荐分支）。
- `path` 依赖**不得**指向包根之外或通过符号链接逃逸；`git` 依赖**必须**记录提交哈希与内容摘要；循环依赖由解析阶段报错。
- `[dev-dependencies]` 不参与发布构建；`[build-dependencies]` 仅用于构建脚本，需声明 `[permissions.build]`。
- 目标条件依赖表键**必须**是合法 `@cfg` 谓词，按 11 的谓词规则求值；未知谓词是 `LI-CFG-0001`。

## 6. 特性

```toml
[features]
default = ["std"]
std = ["dep:codec"]
simd = []
```

- 特性值是依赖字符串数组：`dep:name` 启用可选依赖；`name/feat` 启用依赖特性；裸 `name` 启用本地特性或同名的可选依赖。
- 保留名 `core`、`alloc`、`std`、`exceptions`、`gc`、`proc-macro` **不得**定义（`LI-CFG-0003`）；引用未声明特性或 `dep:` 指向非可选依赖是 `LI-CFG-0002`。

## 7. 构建档位

```toml
[profile.debug]
opt = 0
debug-info = true
panic = "unwind"

[profile.release]
opt = 3
lto = "thin"
panic = "unwind"
debug-info = false

[profile.aggressive]
opt = 3
lto = "fat"
panic = "abort"
```

- `opt` 取 0–3；`lto` 取 `off`/`thin`/`fat`；`debug-info` 布尔；`panic` 取 `unwind`/`abort`；`alloc-error` 取 `abort`/`panic`（见 06）。
- 未知键报错；与目标冲突的档位（如裸机要求 `unwind`）在编译期报 `LI-TARGET-0003`。档位值全部进入来源证明与缓存键。

## 8. 权限

```toml
[permissions]
read = ["src/**"]
network = false
exec = false

[permissions.build]
exec = ["cc"]
read = ["build.rs"]
```

- 权限集合、默认值、路径/主机/命令限制与审计规则以 [`spec/permissions/README.md`](../permissions/README.md) 为准；构建脚本（`build.li`）默认无任何能力。
- 过程宏与构建扩展权限与普通包权限分离；声明更宽权限时**必须**在发布审计中显示并需要签名者确认。

## 9. 工作区与双语文档

```toml
[workspace]
members = ["crates/core", "crates/cli"]
```

- 工作区成员路径**必须**位于工作区根内；成员**不得**同时声明为独立工作区根。
- `description`/`description-zh` 与 `readme` 指向的文件**必须**随包发布；公开库的文档与 API 别名要求见 [`spec/bilingual/README.md`](../bilingual/README.md)。

## 10. 失败行为与错误码

### 10.1 错误码

| 错误码 | 触发条件 | 条款 |
|---|---|---|
| `LI-MANIFEST-0001` | 清单 TOML 语法错误 | §2 |
| `LI-MANIFEST-0002` | 未知键或未知表 | §2 |
| `LI-MANIFEST-0003` | 取值或类型非法、未知枚举值 | §2 |
| `LI-MANIFEST-0004` | 路径越界（绝对路径、`..` 越出包根、主机专属路径、符号链接逃逸）或目标文件缺失 | §2、§5 |
| `LI-CFG-0001` | 目标条件依赖表键使用未知 `@cfg` 谓词 | §5 |
| `LI-CFG-0002` | 引用未声明特性，或 `dep:` 指向非可选依赖 | §6 |
| `LI-CFG-0003` | 用户定义保留特性名 | §6 |
| `LI-TARGET-0003` | 构建档位与目标冲突（如裸机要求 `unwind`） | §7 |

### 10.2 失败行为

- 未知表、未知键、重复键、类型不匹配与未知枚举值**必须**作为清单错误报告，不得忽略（防止拼写错误静默生效）。
- 绝对路径、越出包根的 `..` 路径、主机专属路径与符号链接逃逸**必须**拒绝（`LI-MANIFEST-0004`）。
- 未声明 `[permissions.build]` 的构建脚本**不得**获得任何 IO 或进程创建能力；能力拒绝按权限模型报告（M8 起使用 `LI-PERM-*`，见 [`spec/permissions/README.md`](../permissions/README.md)）。
- 清单解析与校验失败时**不得**产生构建产物；M9 起由 `li manifest check` 统一验证（见 [`README.md`](README.md) §4.1）。

## 11. 验证与符合性（非规范说明）

- 语法负向测试**应该**覆盖未知键/表（`LI-MANIFEST-0002`）、重复键、类型不匹配与未知枚举值（`LI-MANIFEST-0003`）、日期时间与浮点值、非 UTF-8 输入与 `CRLF` 换行。
- 路径测试**应该**覆盖绝对路径、`..` 逃逸包根、主机专属路径与符号链接逃逸，断言 `LI-MANIFEST-0004`。
- 特性测试**应该**覆盖保留特性名拒绝（`LI-CFG-0003`）、未声明特性引用与 `dep:` 非可选依赖（`LI-CFG-0002`），以及 `dep:name`/`name/feat`/裸 `name` 三种写法。
- 依赖测试**应该**覆盖三种来源形式的互斥校验、Git 完整提交哈希要求、`path` 循环依赖拒绝与 `@cfg` 谓词校验（`LI-CFG-0001`）。
- 档位测试**应该**覆盖裸机目标与 `panic = "unwind"` 冲突（`LI-TARGET-0003`）及档位值进入来源证明与缓存键。
- 权限与工作区测试**应该**覆盖构建脚本默认无能力、发布审计显示更宽权限并要求签名者确认，以及工作区成员路径越界拒绝。

## 12. 相关规范

- [`README.md`](README.md)：清单与锁文件总览、确定性与命名规则。
- [`lockfile.md`](lockfile.md)：锁文件格式与校验。
- [`spec/permissions/README.md`](../permissions/README.md)：能力清单、默认拒绝与沙箱执行。
- [`spec/bilingual/README.md`](../bilingual/README.md)：双语文档、公开 API 别名与发布检查。
- [`spec/diagnostics/codes.md`](../diagnostics/codes.md)：错误码定义。
- 语言规格 11（目标配置与条件编译）：[`spec/language/11-conditional-compilation.md`](../language/11-conditional-compilation.md)。
- 语言规格 06（错误处理、panic 与分配失败）：[`spec/language/06-errors.md`](../language/06-errors.md)。
