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

简体中文 | [English](lockfile.en.md)

## 1. 目的与非目标

本规范定义锁文件（lockfile）`li.lock` 的格式、结构、排序规则、来源形式、更新与校验要求及错误码，用以保证依赖解析的可复现性与可审计性。清单与锁文件的共同约束见 [`README.md`](README.zh-CN.md)。

### 1.1 范围

- 定义 `li.lock` 的固定文件名、TOML 子集、顶层结构、字段语义、确定性排序、来源形式与校验和。
- 规定构建时校验、显式更新、发布随附与恶意锁文件拒绝行为。
- 本规范使用 RFC 2119 用语（**必须 / MUST**、**不得 / MUST NOT**、**应该 / SHOULD**、**可以 / MAY**）；标注为“非规范说明”的段落不新增要求。

### 1.2 非目标

- 不定义清单 `li.toml` 的语法与字段（见 [`li-toml.md`](li-toml.zh-CN.md)）。
- 不定义依赖解析器选择版本的算法或索引协议（由 M8–M9 规范补充）。
- 不定义权限能力清单与沙箱执行（见 [`docs/permissions/README.md`](../permissions/README.zh-CN.md)）。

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

- **REQ-LOCK-01**：本文的规范性要求是 §3–§8 中带 `REQ-`、`ERR-`、`BENCH-` 编号的条目；示例与“说明（非规范）”不构成额外要求。
- **REQ-LOCK-02**：本文不得被解释为授予超出 §6 所列的权限；与其他规范冲突时按[术语表](../glossary/README.zh-CN.md) §2.2 的归属划分处理。

## 2. 术语引用

### 2.1 规范用语与术语

本文术语以[术语表](../glossary/README.zh-CN.md)为准；`必须`、`不得`、`应该`、`可以` 按该表 §2.1 解释；模块内出现的专有词在首次出现处以另一语言标注。

### 2.2 相关规范

- [`README.md`](README.zh-CN.md)：清单与锁文件总览、确定性与命名规则。
- [`li-toml.md`](li-toml.zh-CN.md)：清单语法与字段。
- [`docs/permissions/README.md`](../permissions/README.zh-CN.md)：权限声明、锁文件摘要与审计。
- [`docs/diagnostics/codes.zh-CN.md.md`](../diagnostics/codes.zh-CN.md)：`LI-LOCK-*`、`LI-MANIFEST-*`、`LI-CFG-*`、`LI-PERM-*` 条目。
- [`docs/gates/README.md`](../gates/README.zh-CN.md)：M9 包管理与生态门禁。

## 3. 接口契约

本章是本文的接口契约。每个小节对应一条编号条款 `REQ-LOCK-NN`，条款编号与英文版逐一对应；小节内的表格、代码块与规则列表同属该条款。

### 3.1 格式与文档结构（REQ-LOCK-10，原 §2）

#### §2.1 格式与生成规则

- 锁文件固定名为 `li.lock`，使用 TOML 1.0 子集，UTF-8、`LF` 换行；顶层仅允许 `lock-version`、`[[package]]`、`[[root]]` 与 `[metadata]`。
- `lock-version = 1`。锁文件**必须**由工具生成，**不得**手工编辑；编辑器/工具读取**必须**容忍字段顺序变化，但工具写出**必须**按下述顺序规范化。
- 锁文件记录：解析后的全部包（含传递依赖）的名称、版本、来源、内容校验和、启用的特性、依赖边、目标三元组与目标描述哈希、构建档位与影响语义的选项、权限摘要与签名者信息。
- 锁文件**不得**包含时间戳、主机名、绝对路径、环境变量或网络元数据；相同输入的重新解析**必须**字节级一致。

#### §2.2 顶层键

| 键 | 形式 | 作用 |
|---|---|---|
| `lock-version` | 整数 | 锁文件格式版本；当前为 `1`。 |
| `[[root]]` | 表数组 | 每个构建目标一条根解析记录。 |
| `[[package]]` | 表数组 | 每个已解析包（含传递依赖）一条记录。 |
| `[metadata]` | 表 | 锁文件元数据（如签名者）。 |

#### §2.3 示例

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

#### §2.4 排序与规范化

- 排序：`[[root]]` 按 `name`、`version`、`target` 字节序；`[[package]]` 按 `name`、`version`、`source` 字节序；`dependencies` 与 `features` 按字节序升序。

#### §2.5 来源形式与校验和

- `source` 形式：`index+<url>`（内容寻址索引）、`git+<url>?rev=<commit>`、`path+<相对路径>`（路径相对包根且不含 `..` 逃逸）；`checksum` 为内容摘要，路径依赖也**必须**有校验和（防止静默变更，M9 起强制）。

#### §2.6 根条目

- `[[root]]` 记录每个构建目标的解析结果；同一锁文件可含多个 root（工作区成员/多个目标）。`target-desc-hash` 与目标特性集合保证跨目标可复现。

#### §2.7 依赖边

- 依赖边 `dependencies` 采用 `<name> <version>`（同包名多版本时**必须**带版本）；可选依赖仅在启用时出现，并列在 `features` 中。

### 3.2 更新与验证（REQ-LOCK-11，原 §3）

#### §3.1 构建时验证

- `li` 在构建时**必须**验证：锁文件与清单一致、所有校验和匹配、签名者有效（默认开启签名验证）、目标描述哈希存在且与当前工具链目标描述一致。任一失败即拒绝构建并给出稳定错误码。

#### §3.2 显式更新

- 只有显式更新命令（`li update`，M9 实现）可以改写锁文件；未变更依赖时**不得**改动内容。新增依赖、启用新特性或修改目标**必须**产生锁差异并在审计中显示。
- 已签名锁文件（含 `lock-signature`）在未提供 `--key` 时**不得**被静默改写：解析结果与现有锁文件 `[metadata]` 之前的正文逐字节一致时保持原文件并输出 `unchanged: <lockpath>`；不一致时以 `LI-LOCK-0003` 拒绝并要求提供 `--key` 重新签名。

#### §3.3 发布

- 发布包**必须**随包发布锁文件（或由包索引记录对应锁摘要）；`li publish` **必须**校验锁文件签名。

#### §3.4 恶意锁文件

- 恶意锁文件（路径逃逸、校验和不匹配、签名无效、循环依赖、重复包）**必须**被拒绝，错误信息**不得**泄露主机绝对路径。

## 4. 流程

本章描述使用本规格的操作流程，不新增语义规则。

1. 读取 `li.toml` 与已有锁文件。
2. 解析来源、校验和与依赖图。
3. 按 §2.4 的规范化规则排序并生成确定字节序列。
4. 验证锁文件与清单一致性，不一致时按 §3.1 失败。

- **REQ-LOCK-40**：实现**必须**按上述流程顺序执行本规格；任一步失败不得产出被验收的构建产物。

## 5. 错误码

- **ERR-LOCK-01**：本文列出的错误行为**必须**以 §5 所示或[错误码注册表](../diagnostics/codes.zh-CN.md)登记的稳定错误码报告；未登记错误码不得出现在发布构建中。

### 5.1 错误码（M9 起）（ERR-LOCK-01，原 §4）

- 锁文件读写、解析、校验与更新使用 `LI-LOCK-*`（M9 注册）；解析前的清单与命名规则错误沿用 `LI-MANIFEST-*` 与 `LI-CFG-*`。新增错误码**必须**同步登记中英文 [`diagnostics/codes.md`](../diagnostics/codes.zh-CN.md)。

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

## 6. 权限

本模块不定义运行时能力，也不新增权限种类。

- **REQ-LOCK-60**：本文条款不得被解释为授予文件、网络、进程或环境变量访问权限；权限授予、声明与强制以[权限模型](../permissions/README.zh-CN.md)为准。

## 7. 量化指标

| 指标 | 目标 | 测量方法 | 样本量 | 口径 | 回退条件 |
|---|---|---|---|---|---|
| 成对条款与标题 | 中英条款 ID 集合相等，标题深度序列一致 | 运行 §9 中的检查脚本 | 全量文档 | 精确计数，缺失即失败 | 任一不一致即门禁失败 |
| 错误码引用 | 正文引用的错误码均在注册表登记 | 运行 §9 中的检查脚本 | 全量错误码 | 精确计数 | 存在未登记码即门禁失败 |
| 性能阈值 | 本文不设数值性能阈值 | 由[基准规范](../benchmarks/README.zh-CN.md)的 `BENCH-*` 条款给出 | 按基准规范 | 按基准规范 | 未实测不得声称通过 |

- **BENCH-LOCK-01**：本文条款数 7 条、契约小节 2 节，中英两侧数量**必须**相等；测量方法为 §9 的脚本计数，样本为全量文档，回退条件为计数不等即失败。

## 8. 兼容版本

- 本文档冻结于 M0（`spec_version: 0.1.0`，状态 `frozen`）；语义变更只能由新 edition 引入，并至少提前一个 edition 给出废弃警告。
- 错误码与错误行为在 1.0.0 前保持稳定；新增或改变错误码**必须**更新[错误码注册表](../diagnostics/codes.zh-CN.md)并保持中英成对。
- **REQ-LOCK-80**：版本变化**必须**按[门禁规范](../gates/README.zh-CN.md)记录证据；未在目标矩阵声明的目标不得被声称为已支持。

## 9. 验收用例

| 用例 | 类型 | 测试 | 通过标准 |
|---|---|---|---|
| AC-LOCK-01 | 自动化脚本 | 运行本节检查脚本比较中英两侧条款 ID、验收用例 ID 与标题深度序列 | 输出 `ok=True` |
| AC-LOCK-02 | 明确测试项 | 同一输入重复生成的锁文件字节完全一致；篡改校验和与删除条目分别被拒绝 | 用例全部通过，无未预期失败 |
| AC-LOCK-03 | 自动化脚本 | 检查正文所有错误码均在注册表登记 | 未登记错误码 0 个 |

### 9.1 验证关注点

- 确定性测试**应该**固定清单、依赖内容与索引快照，重复解析并比较 `li.lock` 逐字节一致；检查 `[[root]]`、`[[package]]`、`dependencies`、`features` 的字节序排序与 `LF` 换行。
- 过滤测试**应该**确认锁文件不含时间戳、主机名、绝对路径、环境变量或网络元数据。
- 构建校验测试**应该**逐项覆盖：锁文件与清单不一致（`LI-LOCK-0002`）、校验和不匹配、签名无效或缺失（默认开启签名验证）、目标描述哈希缺失或不匹配（`LI-LOCK-0003`）、锁文件解析或版本错误（`LI-LOCK-0001`）。
- 更新测试**应该**确认未变更依赖时锁文件不被改写；新增依赖、启用新特性或修改目标产生锁差异并在审计中显示。
- 安全测试**应该**覆盖恶意锁文件（路径逃逸、校验和不匹配、无效签名、循环依赖、重复包）被拒绝，且错误信息不含主机绝对路径。
- 发布测试**应该**验证发布包随附锁文件（或索引记录锁摘要）且 `li publish` 校验锁文件签名。

### 9.2 验收检查脚本

```sh
python3 - <<'PY'
import re, sys
en = open('docs/manifest/lockfile.en.md', encoding='utf-8').read()
zh = open('docs/manifest/lockfile.zh-CN.md', encoding='utf-8').read()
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
rc = 'REQ-LOCK'
ac = 'AC-LOCK'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 7
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
