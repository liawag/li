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

## 1. 语法

- `li.toml` 是 TOML 1.0 子集：表、内联表、数组、字符串（基本/字面量/多行）、整数、布尔；**不**支持日期时间与浮点配置值（出现即清单错误）。键名 ASCII snake_case；文件必须 UTF-8、`LF` 换行。
- 未知表、未知键、重复键、类型不匹配、未知枚举值都是清单错误；错误码 `LI-MANIFEST-0001`（语法）、`0002`（未知键/表）、`0003`（取值非法）、`0004`（路径越界或目标缺失）。
- 值中可以引用工作区相对路径；**不得**出现绝对路径、`..` 越出包根或主机专属路径（`LI-MANIFEST-0004`）。

## 2. 顶层与 `[package]`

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

## 3. 目标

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
- `[build]` 可选，`script` 指向包内 `build.li`；构建扩展的运行受权限约束并在非虚拟机沙箱中执行。未声明 `[permissions.build]` 时脚本不得进行任何 IO 或进程创建。

## 4. 依赖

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

- 来源形式互斥：`path`、`git`（必须锁定 `rev` 为完整提交哈希，或 `tag` 解析后写入锁文件）、`version` + `index`（内容寻址索引）。
- 可选键：`package`（改名依赖）、`features`（加性特性）、`default-features`（布尔）、`optional`（布尔）、`index`、`rev`/`tag`/`branch`（Git 不推荐分支）。
- `path` 依赖不得指向包根之外或通过符号链接逃逸；`git` 依赖必须记录提交哈希与内容摘要；循环依赖由解析阶段报错。
- `[dev-dependencies]` 不参与发布构建；`[build-dependencies]` 仅用于构建脚本，需声明 `[permissions.build]`。
- 目标条件依赖表键必须是合法 `@cfg` 谓词，按 11 的谓词规则求值；未知谓词是 `LI-CFG-0001`。

## 5. 特性

```toml
[features]
default = ["std"]
std = ["dep:codec"]
simd = []
```

- 特性值是依赖字符串数组：`dep:name` 启用可选依赖；`name/feat` 启用依赖特性；裸 `name` 启用本地特性或同名的可选依赖。
- 保留名 `core`、`alloc`、`std`、`exceptions`、`gc`、`proc-macro` 不得定义（`LI-CFG-0003`）；引用未声明特性或 `dep:` 指向非可选依赖是 `LI-CFG-0002`。

## 6. 构建档位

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

## 7. 权限

```toml
[permissions]
read = ["src/**"]
network = false
exec = false

[permissions.build]
exec = ["cc"]
read = ["build.rs"]
```

- 权限集合、默认值、路径/主机/命令限制与审计规则以 `spec/permissions/` 为准；构建脚本（`build.li`）默认无任何能力。
- 过程宏与构建扩展权限与普通包权限分离；声明更宽权限时必须在发布审计中显示并需要签名者确认。

## 8. 双语文档与工作区

```toml
[workspace]
members = ["crates/core", "crates/cli"]
```

- 工作区成员路径必须位于工作区根内；成员不能同时声明为独立工作区根。
- `description`/`description-zh` 与 `readme` 指向的文件必须随包发布；公开库的文档与 API 别名要求见 `spec/bilingual/`。
