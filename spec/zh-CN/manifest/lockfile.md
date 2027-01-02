---
title: 锁文件规范
document_id: LI-SPEC-MANIFEST-020
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: zh-CN
---

# 锁文件规范

## 摘要

本规范定义锁文件（lockfile）`li.lock` 的格式、结构、排序规则、来源形式、更新与校验要求及错误码，用以保证依赖解析的可复现性与可审计性。清单与锁文件的共同约束见 [`README.md`](README.md)。

## 1. 范围、非目标与读者

### 1.1 范围

- 定义 `li.lock` 的固定文件名、TOML 子集、顶层结构、字段语义、确定性排序、来源形式与校验和。
- 规定构建时校验、显式更新、发布随附与恶意锁文件拒绝行为。
- 本规范使用 RFC 2119 用语（**必须 / MUST**、**不得 / MUST NOT**、**应该 / SHOULD**、**可以 / MAY**）；标注为“非规范说明”的段落不新增要求。

### 1.2 非目标

- 不定义清单 `li.toml` 的语法与字段（见 [`li-toml.md`](li-toml.md)）。
- 不定义依赖解析器选择版本的算法或索引协议（由 M8–M9 规范补充）。
- 不定义权限能力清单与沙箱执行（见 [`spec/permissions/README.md`](../permissions/README.md)）。

### 1.3 读者

面向依赖解析器与包管理实现者、构建与发布工具实现者、供应链审计人员，以及规范评审人员。

### 1.4 术语

| 中文 | English | 含义 |
|---|---|---|
| 锁文件 | lockfile | 固定名为 `li.lock` 的解析结果记录。 |
| 解析 | resolution | 由清单、依赖内容与索引快照确定精确依赖图的过程。 |
| 根条目 | root entry | `[[root]]`，记录一个构建目标的解析结果。 |
| 包条目 | package entry | `[[package]]`，记录一个已解析包（含传递依赖）。 |
| 来源形式 | source form | `index+<url>`、`git+<url>?rev=<commit>` 或 `path+<相对路径>`。 |
| 校验和 | checksum | 内容寻址摘要，路径依赖同样必须携带。 |
| 目标描述哈希 | target description hash | 工具链目标描述的哈希，用于跨目标可复现校验。 |
| 依赖边 | dependency edge | `dependencies` 中的 `<name> <version>` 记录。 |
| 签名者 | signer | `[metadata]` 中记录并对锁文件签名的身份。 |

## 2. 格式与文档结构

### 2.1 格式与生成规则

- 锁文件固定名为 `li.lock`，使用 TOML 1.0 子集，UTF-8、`LF` 换行；顶层仅允许 `lock-version`、`[[package]]`、`[[root]]` 与 `[metadata]`。
- `lock-version = 1`。锁文件**必须**由工具生成，**不得**手工编辑；编辑器/工具读取**必须**容忍字段顺序变化，但工具写出**必须**按下述顺序规范化。
- 锁文件记录：解析后的全部包（含传递依赖）的名称、版本、来源、内容校验和、启用的特性、依赖边、目标三元组与目标描述哈希、构建档位与影响语义的选项、权限摘要与签名者信息。
- 锁文件**不得**包含时间戳、主机名、绝对路径、环境变量或网络元数据；相同输入的重新解析**必须**字节级一致。

### 2.2 顶层键

| 键 | 形式 | 作用 |
|---|---|---|
| `lock-version` | 整数 | 锁文件格式版本；当前为 `1`。 |
| `[[root]]` | 表数组 | 每个构建目标一条根解析记录。 |
| `[[package]]` | 表数组 | 每个已解析包（含传递依赖）一条记录。 |
| `[metadata]` | 表 | 锁文件元数据（如签名者）。 |

### 2.3 示例

```toml
lock-version = 1

[[root]]
name = "example"
version = "0.1.0"
target = "x86_64-unknown-linux-gnu"
target-desc-hash = "sha256:..."
profile = "release"
features = ["default", "std"]
permissions = ["read"]

[[package]]
name = "codec"
version = "1.2.3"
source = "index+https://example.invalid/index"
checksum = "sha256:..."        # 内容寻址摘要
features = ["simd"]
dependencies = ["math 0.4.1"]

[[package]]
name = "math"
version = "0.4.1"
source = "path+../math"
checksum = "sha256:..."

[metadata]
lock-signer = "li-dev"
lock-pubkey = "<64 位十六进制 Ed25519 公钥>"
lock-signature = "<128 位十六进制 Ed25519 签名>"
```

### 2.4 排序与规范化

- 排序：`[[root]]` 按 `name`、`version`、`target` 字节序；`[[package]]` 按 `name`、`version`、`source` 字节序；`dependencies` 与 `features` 按字节序升序。

### 2.5 来源形式与校验和

- `source` 形式：`index+<url>`（内容寻址索引）、`git+<url>?rev=<commit>`、`path+<相对路径>`（路径相对包根且不含 `..` 逃逸）；`checksum` 为内容摘要，路径依赖也**必须**有校验和（防止静默变更，M9 起强制）。

### 2.6 根条目

- `[[root]]` 记录每个构建目标的解析结果；同一锁文件可含多个 root（工作区成员/多个目标）。`target-desc-hash` 与目标特性集合保证跨目标可复现。

### 2.7 依赖边

- 依赖边 `dependencies` 采用 `<name> <version>`（同包名多版本时**必须**带版本）；可选依赖仅在启用时出现，并列在 `features` 中。

## 3. 更新与验证

### 3.1 构建时验证

- `li` 在构建时**必须**验证：锁文件与清单一致、所有校验和匹配、签名者有效（默认开启签名验证）、目标描述哈希存在且与当前工具链目标描述一致。任一失败即拒绝构建并给出稳定错误码。

### 3.2 显式更新

- 只有显式更新命令（`li update`，M9 实现）可以改写锁文件；未变更依赖时**不得**改动内容。新增依赖、启用新特性或修改目标**必须**产生锁差异并在审计中显示。
- 已签名锁文件（含 `lock-signature`）在未提供 `--key` 时**不得**被静默改写：解析结果与现有锁文件 `[metadata]` 之前的正文逐字节一致时保持原文件并输出 `unchanged: <lockpath>`；不一致时以 `LI-LOCK-0003` 拒绝并要求提供 `--key` 重新签名。

### 3.3 发布

- 发布包**必须**随包发布锁文件（或由包索引记录对应锁摘要）；`li publish` **必须**校验锁文件签名。

### 3.4 恶意锁文件

- 恶意锁文件（路径逃逸、校验和不匹配、签名无效、循环依赖、重复包）**必须**被拒绝，错误信息**不得**泄露主机绝对路径。

## 4. 错误码（M9 起）

- 锁文件读写、解析、校验与更新使用 `LI-LOCK-*`（M9 注册）；解析前的清单与命名规则错误沿用 `LI-MANIFEST-*` 与 `LI-CFG-*`。新增错误码**必须**同步登记中英文 [`diagnostics/codes.md`](../diagnostics/codes.md)。

| 错误码 | 触发条件 |
|---|---|
| `LI-LOCK-0001` | 锁文件解析或版本错误 |
| `LI-LOCK-0002` | 锁文件与清单不一致 |
| `LI-LOCK-0003` | 校验和、签名或目标描述哈希不匹配 |
| `LI-MANIFEST-*`、`LI-CFG-*` | 解析前的清单与命名规则错误（沿用既有错误码） |

失败行为：

- 任一验证失败**必须**拒绝构建并报告稳定错误码，不得继续产出。
- 锁文件与清单不一致时不得静默升级依赖，必须要求显式更新（见 §3.2）。
- 恶意锁文件拒绝信息不得包含主机绝对路径（见 §3.4）。

## 5. 验证与符合性（非规范说明）

- 确定性测试**应该**固定清单、依赖内容与索引快照，重复解析并比较 `li.lock` 逐字节一致；检查 `[[root]]`、`[[package]]`、`dependencies`、`features` 的字节序排序与 `LF` 换行。
- 过滤测试**应该**确认锁文件不含时间戳、主机名、绝对路径、环境变量或网络元数据。
- 构建校验测试**应该**逐项覆盖：锁文件与清单不一致（`LI-LOCK-0002`）、校验和不匹配、签名无效或缺失（默认开启签名验证）、目标描述哈希缺失或不匹配（`LI-LOCK-0003`）、锁文件解析或版本错误（`LI-LOCK-0001`）。
- 更新测试**应该**确认未变更依赖时锁文件不被改写；新增依赖、启用新特性或修改目标产生锁差异并在审计中显示。
- 安全测试**应该**覆盖恶意锁文件（路径逃逸、校验和不匹配、无效签名、循环依赖、重复包）被拒绝，且错误信息不含主机绝对路径。
- 发布测试**应该**验证发布包随附锁文件（或索引记录锁摘要）且 `li publish` 校验锁文件签名。

## 6. 相关规范

- [`README.md`](README.md)：清单与锁文件总览、确定性与命名规则。
- [`li-toml.md`](li-toml.md)：清单语法与字段。
- [`spec/permissions/README.md`](../permissions/README.md)：权限声明、锁文件摘要与审计。
- [`spec/diagnostics/codes.md`](../diagnostics/codes.md)：`LI-LOCK-*`、`LI-MANIFEST-*`、`LI-CFG-*`、`LI-PERM-*` 条目。
- [`spec/gates/README.md`](../gates/README.md)：M9 包管理与生态门禁。
