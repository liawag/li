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

简体中文 | [English](li-toml.en.md)

## 1. 目的与非目标

本规范定义包清单（manifest）文件 `li.toml` 的语法子集、顶层与 `[package]` 字段、目标、依赖、特性、构建档位、权限声明、工作区与双语文档要求，以及对应的失败行为与错误码。清单与锁文件的共同约束见 [`README.md`](README.zh-CN.md)。

### 1.1 范围

- 定义 `li.toml` 接受的 TOML 1.0 子集、键与路径规则、必填字段、各配置表及其错误码。
- 本规范使用 RFC 2119 用语（**必须 / MUST**、**不得 / MUST NOT**、**应该 / SHOULD**、**可以 / MAY**）；标注为“非规范说明”的段落不新增要求。

### 1.2 非目标

- 不定义锁文件格式与解析算法（见 [`lockfile.md`](lockfile.zh-CN.md)）。
- 不定义权限能力清单与沙箱实现（见 [`docs/permissions/README.md`](../permissions/README.zh-CN.md)）。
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
| 权限 | permission | 具名能力与参数约束，见 [`docs/permissions/README.md`](../permissions/README.zh-CN.md)。 |
| 工作区 | workspace | 由根清单聚合的成员包集合。 |

- **REQ-TOML-01**：本文的规范性要求是 §3–§8 中带 `REQ-`、`ERR-`、`BENCH-` 编号的条目；示例与“说明（非规范）”不构成额外要求。
- **REQ-TOML-02**：本文不得被解释为授予超出 §6 所列的权限；与其他规范冲突时按[术语表](../glossary/README.zh-CN.md) §2.2 的归属划分处理。

## 2. 术语引用

### 2.1 规范用语与术语

本文术语以[术语表](../glossary/README.zh-CN.md)为准；`必须`、`不得`、`应该`、`可以` 按该表 §2.1 解释；模块内出现的专有词在首次出现处以另一语言标注。

### 2.2 相关规范

- [`README.md`](README.zh-CN.md)：清单与锁文件总览、确定性与命名规则。
- [`lockfile.md`](lockfile.zh-CN.md)：锁文件格式与校验。
- [`docs/permissions/README.md`](../permissions/README.zh-CN.md)：能力清单、默认拒绝与沙箱执行。
- [`docs/bilingual/README.md`](../bilingual/README.zh-CN.md)：双语文档、公开 API 别名与发布检查。
- [`docs/diagnostics/codes.zh-CN.md.md`](../diagnostics/codes.zh-CN.md)：错误码定义。
- 语言规格 11（目标配置与条件编译）：[`docs/language/11-conditional-compilation.md`](../language/11-conditional-compilation.zh-CN.md)。
- 语言规格 06（错误处理、panic 与分配失败）：[`docs/language/06-errors.md`](../language/06-errors.zh-CN.md)。

## 3. 接口契约

本章是本文的接口契约。每个小节对应一条编号条款 `REQ-TOML-NN`，条款编号与英文版逐一对应；小节内的表格、代码块与规则列表同属该条款。

### 3.1 语法（REQ-TOML-10，原 §2）

- `li.toml` 是 TOML 1.0 子集：表、内联表、数组、字符串（基本/字面量/多行）、整数、布尔；**不**支持日期时间与浮点配置值（出现即清单错误）。键名 ASCII snake_case；文件**必须** UTF-8、`LF` 换行。
- 未知表、未知键、重复键、类型不匹配、未知枚举值都是清单错误；错误码 `LI-MANIFEST-0001`（语法）、`LI-MANIFEST-0002`（未知键/表）、`LI-MANIFEST-0003`（取值非法）、`LI-MANIFEST-0004`（路径越界或目标缺失）。
- 值中可以引用工作区相对路径；**不得**出现绝对路径、`..` 越出包根或主机专属路径（`LI-MANIFEST-0004`）。

失败条件汇总见 §10。

### 3.2 顶层与 `[package]`（REQ-TOML-11，原 §3）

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

### 3.3 目标（REQ-TOML-12，原 §4）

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

### 3.4 依赖（REQ-TOML-13，原 §5）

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

### 3.5 特性（REQ-TOML-14，原 §6）

```toml
[features]
default = ["std"]
std = ["dep:codec"]
simd = []
```

- 特性值是依赖字符串数组：`dep:name` 启用可选依赖；`name/feat` 启用依赖特性；裸 `name` 启用本地特性或同名的可选依赖。
- 保留名 `core`、`alloc`、`std`、`exceptions`、`gc`、`proc-macro` **不得**定义（`LI-CFG-0003`）；引用未声明特性或 `dep:` 指向非可选依赖是 `LI-CFG-0002`。

### 3.6 构建档位（REQ-TOML-15，原 §7）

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

### 3.7 权限（REQ-TOML-16，原 §8）

```toml
[permissions]
read = ["src/**"]
network = false
exec = false

[permissions.build]
exec = ["cc"]
read = ["build.rs"]
```

- 权限集合、默认值、路径/主机/命令限制与审计规则以 [`docs/permissions/README.md`](../permissions/README.zh-CN.md) 为准；构建脚本（`build.li`）默认无任何能力。
- 过程宏与构建扩展权限与普通包权限分离；声明更宽权限时**必须**在发布审计中显示并需要签名者确认。

### 3.8 工作区与双语文档（REQ-TOML-17，原 §9）

```toml
[workspace]
members = ["crates/core", "crates/cli"]
```

- 工作区成员路径**必须**位于工作区根内；成员**不得**同时声明为独立工作区根。
- `description`/`description-zh` 与 `readme` 指向的文件**必须**随包发布；公开库的文档与 API 别名要求见 [`docs/bilingual/README.md`](../bilingual/README.zh-CN.md)。

## 4. 流程

本章描述使用本规格的操作流程，不新增语义规则。

1. 解析 TOML 子集，拒绝重复键与未知表。
2. 按 §3 的字段契约解析 `[package]`、目标与依赖。
3. 解析特性、构建档位、权限与工作区设置。
4. 产出规范化清单对象供锁文件与构建使用。

- **REQ-TOML-40**：实现**必须**按上述流程顺序执行本规格；任一步失败不得产出被验收的构建产物。

## 5. 错误码

- **ERR-TOML-01**：本文列出的错误行为**必须**以 §5 所示或[错误码注册表](../diagnostics/codes.zh-CN.md)登记的稳定错误码报告；未登记错误码不得出现在发布构建中。

### 5.1 失败行为与错误码（ERR-TOML-01，原 §10）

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
- 未声明 `[permissions.build]` 的构建脚本**不得**获得任何 IO 或进程创建能力；能力拒绝按权限模型报告（M8 起使用 `LI-PERM-*`，见 [`docs/permissions/README.md`](../permissions/README.zh-CN.md)）。
- 清单解析与校验失败时**不得**产生构建产物；M9 起由 `li manifest check` 统一验证（见 [`README.md`](README.zh-CN.md) §4.1）。

## 6. 权限

本模块不定义运行时能力，也不新增权限种类。

- **REQ-TOML-60**：本文条款不得被解释为授予文件、网络、进程或环境变量访问权限；权限授予、声明与强制以[权限模型](../permissions/README.zh-CN.md)为准。

## 7. 量化指标

| 指标 | 目标 | 测量方法 | 样本量 | 口径 | 回退条件 |
|---|---|---|---|---|---|
| 成对条款与标题 | 中英条款 ID 集合相等，标题深度序列一致 | 运行 §9 中的检查脚本 | 全量文档 | 精确计数，缺失即失败 | 任一不一致即门禁失败 |
| 错误码引用 | 正文引用的错误码均在注册表登记 | 运行 §9 中的检查脚本 | 全量错误码 | 精确计数 | 存在未登记码即门禁失败 |
| 性能阈值 | 本文不设数值性能阈值 | 由[基准规范](../benchmarks/README.zh-CN.md)的 `BENCH-*` 条款给出 | 按基准规范 | 按基准规范 | 未实测不得声称通过 |

- **BENCH-TOML-01**：本文条款数 13 条、契约小节 8 节，中英两侧数量**必须**相等；测量方法为 §9 的脚本计数，样本为全量文档，回退条件为计数不等即失败。

## 8. 兼容版本

- 本文档冻结于 M0（`spec_version: 0.1.0`，状态 `frozen`）；语义变更只能由新 edition 引入，并至少提前一个 edition 给出废弃警告。
- 错误码与错误行为在 1.0.0 前保持稳定；新增或改变错误码**必须**更新[错误码注册表](../diagnostics/codes.zh-CN.md)并保持中英成对。
- **REQ-TOML-80**：版本变化**必须**按[门禁规范](../gates/README.zh-CN.md)记录证据；未在目标矩阵声明的目标不得被声称为已支持。

## 9. 验收用例

| 用例 | 类型 | 测试 | 通过标准 |
|---|---|---|---|
| AC-TOML-01 | 自动化脚本 | 运行本节检查脚本比较中英两侧条款 ID、验收用例 ID 与标题深度序列 | 输出 `ok=True` |
| AC-TOML-02 | 明确测试项 | §3–§9 的每个字段与取值约束都有合法与非法样例，非法样例命中 §5 错误码表中的对应错误码 | 用例全部通过，无未预期失败 |
| AC-TOML-03 | 自动化脚本 | 检查正文所有错误码均在注册表登记 | 未登记错误码 0 个 |

### 9.1 验证关注点

- 语法负向测试**应该**覆盖未知键/表（`LI-MANIFEST-0002`）、重复键、类型不匹配与未知枚举值（`LI-MANIFEST-0003`）、日期时间与浮点值、非 UTF-8 输入与 `CRLF` 换行。
- 路径测试**应该**覆盖绝对路径、`..` 逃逸包根、主机专属路径与符号链接逃逸，断言 `LI-MANIFEST-0004`。
- 特性测试**应该**覆盖保留特性名拒绝（`LI-CFG-0003`）、未声明特性引用与 `dep:` 非可选依赖（`LI-CFG-0002`），以及 `dep:name`/`name/feat`/裸 `name` 三种写法。
- 依赖测试**应该**覆盖三种来源形式的互斥校验、Git 完整提交哈希要求、`path` 循环依赖拒绝与 `@cfg` 谓词校验（`LI-CFG-0001`）。
- 档位测试**应该**覆盖裸机目标与 `panic = "unwind"` 冲突（`LI-TARGET-0003`）及档位值进入来源证明与缓存键。
- 权限与工作区测试**应该**覆盖构建脚本默认无能力、发布审计显示更宽权限并要求签名者确认，以及工作区成员路径越界拒绝。

### 9.2 验收检查脚本

```sh
python3 - <<'PY'
import re, sys
en = open('docs/manifest/li-toml.en.md', encoding='utf-8').read()
zh = open('docs/manifest/li-toml.zh-CN.md', encoding='utf-8').read()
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
rc = 'REQ-TOML'
ac = 'AC-TOML'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 13
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
