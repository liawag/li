---
title: 清单与锁文件规范总览
document_id: LI-SPEC-MANIFEST-001
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: zh-CN
---

# 清单与锁文件规范总览

简体中文 | [English](README.md)

## 1. 目的与非目标

本规范定义 li 包元数据体系中**清单**（manifest，`li.toml`）与**锁文件**（lockfile，`li.lock`）的分工、共同约束、确定性与版本规则。清单语法见 [`li-toml.md`](li-toml.zh-CN.md)，锁文件格式见 [`lockfile.md`](lockfile.zh-CN.md)。

### 1.1 范围

- 定义清单与锁文件的角色、包布局、依赖来源原则、命名与特性约束、权限与许可证声明、确定性要求及版本兼容规则。
- 为 [`li-toml.md`](li-toml.zh-CN.md) 与 [`lockfile.md`](lockfile.zh-CN.md) 提供共同约束；两份专项规范细化语法与格式。
- 本规范使用 RFC 2119 用语（**必须 / MUST**、**不得 / MUST NOT**、**应该 / SHOULD**、**可以 / MAY**）；标注为“非规范说明”的段落不新增要求。

### 1.2 非目标

- 不定义每个清单表的完整键集合（见 [`li-toml.md`](li-toml.zh-CN.md)）。
- 不定义锁文件字段的完整格式与更新算法（见 [`lockfile.md`](lockfile.zh-CN.md)）。
- 不定义权限能力清单与沙箱执行机制（见 [`docs/permissions/README.md`](../permissions/README.zh-CN.md)）。

### 1.3 读者

面向包作者、包管理与依赖解析实现者、构建工具与审计工具实现者，以及供应链安全与规范评审人员。

- **REQ-MAN-01**：本文的规范性要求是 §3–§8 中带 `REQ-`、`ERR-`、`BENCH-` 编号的条目；示例与“说明（非规范）”不构成额外要求。
- **REQ-MAN-02**：本文不得被解释为授予超出 §6 所列的权限；与其他规范冲突时按[术语表](../glossary/README.zh-CN.md) §2.2 的归属划分处理。

## 2. 术语引用

### 2.1 规范用语与术语

| 中文 | English | 含义 |
|---|---|---|
| 清单 | manifest | 包根的 `li.toml`，声明包身份、目标、依赖、特性、构建档位、权限与许可证。 |
| 锁文件 | lockfile | 记录一次解析的精确依赖图、来源、校验和、特性集合与目标配置的 `li.lock`。 |
| 包 | package | 具有独立清单与命名空间的发布或工作区单元。 |
| 目标 | target | 包内声明的库、二进制或构建脚本等构建对象。 |
| 特性 | feature | 加性布尔开关，用于条件启用代码或可选依赖。 |
| 工作区 | workspace | 由根清单聚合的多个包成员。 |
| 依赖来源 | dependency source | 解析依赖所用的路径、Git 提交或内容寻址包索引。 |
| 内容寻址包 | content-addressed package | 以内容摘要寻址并校验的包。 |
| 构建档位 | build profile | 优化、LTO、调试信息与 panic 策略等档位配置。 |
| 构建扩展 | build extension | 通过 `build.li` 声明、受权限约束并在非虚拟机沙箱中执行的构建脚本。 |
| 构建来源证明 | build provenance | 记录源码、工具链、选项、权限与产物哈希的可验证记录。 |
| SPDX 表达式 | SPDX expression | 许可证的标准机器可读表达式。 |

### 2.2 相关规范

- [`li-toml.md`](li-toml.zh-CN.md)：清单语法、顶层字段、目标、依赖、特性、构建档位、权限与工作区。
- [`lockfile.md`](lockfile.zh-CN.md)：锁文件格式、排序、来源形式、更新与校验。
- [`docs/permissions/README.md`](../permissions/README.zh-CN.md)：能力清单、默认拒绝与沙箱执行。
- [`docs/diagnostics/codes.zh-CN.md.md`](../diagnostics/codes.zh-CN.md)：`LI-MANIFEST-*`、`LI-CFG-*`、`LI-LOCK-*`、`LI-PERM-*` 条目。
- [`docs/bilingual/README.md`](../bilingual/README.zh-CN.md)：公开库双语文档与 API 别名要求。
- [`docs/gates/README.md`](../gates/README.zh-CN.md)：M8/M9 包管理、审计与签名验证门禁。

## 3. 接口契约

本章是本文的接口契约。每个小节对应一条编号条款 `REQ-MAN-NN`，条款编号与英文版逐一对应；小节内的表格、代码块与规则列表同属该条款。

### 3.1 文档角色与包布局（REQ-MAN-10，原 §3）

#### §3.1 清单

- **清单** `li.toml` 声明包身份、目标（库/二进制）、依赖、特性、构建档位、权限与许可证；它是包的唯一权威配置。详细语法见 [`li-toml.md`](li-toml.zh-CN.md)。

#### §3.2 锁文件

- **锁文件** `li.lock` 记录一次解析的精确依赖图、来源、校验和、特性集合与目标配置，保证可复现构建与审计；详细格式见 [`lockfile.md`](lockfile.zh-CN.md)。

#### §3.3 依赖来源

- 依赖来源默认**无中心仓库**：可以是本地路径、Git 提交、内容寻址包（可插拔索引）。所有来源进入锁文件并带内容校验和；签名验证默认开启（`AGENTS.md` 定案）。

#### §3.4 包布局

- 包根含 `li.toml`、可选 `li.lock`、`src/`、可选 `build.li`、`tests/`、`benches/`、`examples/`；官方库按 `libs/<总分类>/<子分类>/<包名>/li.toml + src/`。

示意布局（非规范说明）：

```text
<package>/
├── li.toml          # 清单（必须）
├── li.lock          # 锁文件（可选；发布/构建按规范生成与校验）
├── src/             # 源码
├── build.li         # 构建扩展（可选）
├── tests/           # 测试
├── benches/         # 基准
└── examples/        # 示例
```

### 3.2 规范要求（REQ-MAN-11，原 §4）

#### §4.1 校验与严格解析

- 清单与锁文件**必须**是合法 UTF-8；**必须**通过 `li manifest check`（M9 起）验证；未知字段是错误而非忽略（防止拼写错误静默生效）。

#### §4.2 命名与多版本

- 同一包内目标名**必须**唯一；包名**必须**匹配 `[a-z][a-z0-9_-]*`，长度 1–64。
- 同一依赖图中同包名不同版本的规则以锁文件为准：允许共存，但**必须**显式声明。

#### §4.3 特性

- 特性是加性布尔开关；`default` 特性**可以**声明；可选依赖隐式产生同名特性。
- 保留特性名（`core`、`alloc`、`std`、`exceptions`、`gc`、`proc-macro`）用户**不得**定义（`LI-CFG-0003`）。

#### §4.4 权限与许可证

- 权限声明（`[permissions]`）**必须**与锁文件、构建来源证明和审计绑定；未声明能力默认拒绝（见 [`docs/permissions/README.md`](../permissions/README.zh-CN.md)）。
- 许可证：编译器/核心工具链 Apache-2.0；标准库 Apache-2.0 OR MIT；商业层独立授权；清单 `license` 字段**必须**使用 SPDX 表达式，签名与供应链审计不设付费墙。

#### §4.5 确定性

- 清单到锁文件的解析**必须**确定：同一清单、同一依赖内容、同一索引快照产生逐字节相同的 `li.lock`（包按名称/版本/来源排序，换行统一 `LF`）。
- 锁文件**不得**记录时间戳、主机名、绝对路径或网络元数据；**不得**在未变更依赖时自动改写。
- 构建时若锁文件与清单不一致，**必须**报错并要求显式更新锁定，**不得**静默升级依赖。

#### §4.6 版本与兼容

- `edition` 是语言版次（如 `2026`），与编译器版本解耦；破坏性语言变更通过新版次引入。
- 包版本遵循语义化版本；`version` 字段与发布元数据一致；清单格式版本由 `manifest-version` 声明。

#### §4.7 过程宏与构建扩展

- 过程宏包声明 `proc-macro = true`，**必须**仅以稳定 ABI 动态加载并在非虚拟机沙箱中运行。
- 构建扩展**必须**通过 `build.li` 与声明的权限受控执行。

## 4. 流程

本章描述使用本规格的操作流程，不新增语义规则。

1. 读取 `li.toml` 并严格解析，未知键与类型错误即失败。
2. 解析依赖来源（路径、注册表、代码托管源）与锁文件的对应关系。
3. 校验版本要求、特性、权限与许可证声明。
4. 生成或验证锁文件，确认构建确定性。

- **REQ-MAN-40**：实现**必须**按上述流程顺序执行本规格；任一步失败不得产出被验收的构建产物。

## 5. 错误码

- **ERR-MAN-01**：本文列出的错误行为**必须**以 §5 所示或[错误码注册表](../diagnostics/codes.zh-CN.md)登记的稳定错误码报告；未登记错误码不得出现在发布构建中。

### 5.1 错误行为与错误码（ERR-MAN-01，原 §5）

下表汇总清单与锁文件相关失败条件及其稳定错误码；条款以对应规范为准。

| 失败条件 | 错误码 | 规范位置 |
|---|---|---|
| 清单 TOML 语法错误 | `LI-MANIFEST-0001` | [`li-toml.md`](li-toml.zh-CN.md) §2 |
| 清单未知键或未知表 | `LI-MANIFEST-0002` | [`li-toml.md`](li-toml.zh-CN.md) §2 |
| 清单取值或类型非法、未知枚举值 | `LI-MANIFEST-0003` | [`li-toml.md`](li-toml.zh-CN.md) §2 |
| 路径越界或目标文件缺失 | `LI-MANIFEST-0004` | [`li-toml.md`](li-toml.zh-CN.md) §2 |
| 使用或启用未声明特性、`dep:` 指向非可选依赖 | `LI-CFG-0002` | [`li-toml.md`](li-toml.zh-CN.md) §6 |
| 用户重定义保留特性名 | `LI-CFG-0003` | [`li-toml.md`](li-toml.zh-CN.md) §6 |
| 锁文件解析或版本错误 | `LI-LOCK-0001` | [`lockfile.md`](lockfile.zh-CN.md)（M9 注册） |
| 锁文件与清单不一致 | `LI-LOCK-0002` | [`lockfile.md`](lockfile.zh-CN.md)（M9 注册） |
| 校验和、签名或目标描述哈希不匹配 | `LI-LOCK-0003` | [`lockfile.md`](lockfile.zh-CN.md)（M9 注册） |
| 权限被拒绝或能力未声明 | `LI-PERM-0001` | [`docs/permissions/README.md`](../permissions/README.zh-CN.md)（M8 注册） |

失败行为约束：

- 未知字段**必须**作为错误报告，不得忽略；路径逃逸**必须**以 `LI-MANIFEST-0004` 拒绝。
- 构建时锁文件与清单不一致、校验和或签名验证失败时，构建**必须**失败并给出稳定错误码，不得静默升级或自动改写锁文件（详见 [`lockfile.md`](lockfile.zh-CN.md) §3）。

## 6. 权限

本模块不定义运行时能力，也不新增权限种类。

- **REQ-MAN-60**：本文条款不得被解释为授予文件、网络、进程或环境变量访问权限；权限授予、声明与强制以[权限模型](../permissions/README.zh-CN.md)为准。

## 7. 量化指标

| 指标 | 目标 | 测量方法 | 样本量 | 口径 | 回退条件 |
|---|---|---|---|---|---|
| 成对条款与标题 | 中英条款 ID 集合相等，标题深度序列一致 | 运行 §9 中的检查脚本 | 全量文档 | 精确计数，缺失即失败 | 任一不一致即门禁失败 |
| 错误码引用 | 正文引用的错误码均在注册表登记 | 运行 §9 中的检查脚本 | 全量错误码 | 精确计数 | 存在未登记码即门禁失败 |
| 性能阈值 | 本文不设数值性能阈值 | 由[基准规范](../benchmarks/README.zh-CN.md)的 `BENCH-*` 条款给出 | 按基准规范 | 按基准规范 | 未实测不得声称通过 |

- **BENCH-MAN-01**：本文条款数 7 条、契约小节 2 节，中英两侧数量**必须**相等；测量方法为 §9 的脚本计数，样本为全量文档，回退条件为计数不等即失败。

## 8. 兼容版本

- 本文档冻结于 M0（`spec_version: 0.1.0`，状态 `frozen`）；语义变更只能由新 edition 引入，并至少提前一个 edition 给出废弃警告。
- 错误码与错误行为在 1.0.0 前保持稳定；新增或改变错误码**必须**更新[错误码注册表](../diagnostics/codes.zh-CN.md)并保持中英成对。
- **REQ-MAN-80**：版本变化**必须**按[门禁规范](../gates/README.zh-CN.md)记录证据；未在目标矩阵声明的目标不得被声称为已支持。

## 9. 验收用例

| 用例 | 类型 | 测试 | 通过标准 |
|---|---|---|---|
| AC-MAN-01 | 自动化脚本 | 运行本节检查脚本比较中英两侧条款 ID、验收用例 ID 与标题深度序列 | 输出 `ok=True` |
| AC-MAN-02 | 明确测试项 | §4 的七组规范要求各有通过用例与拒绝用例；清单声明的权限与锁文件记录一致 | 用例全部通过，无未预期失败 |
| AC-MAN-03 | 自动化脚本 | 检查正文所有错误码均在注册表登记 | 未登记错误码 0 个 |

### 9.1 验证关注点

- 确定性测试**应该**对同一清单、依赖内容与索引快照重复解析，比较 `li.lock` 逐字节一致，并检查排序与 `LF` 换行。
- 负向测试**应该**覆盖未知键、重复键、类型不匹配、路径逃逸与符号链接逃逸，并断言 `LI-MANIFEST-*` 错误码。
- 特性测试**应该**覆盖保留特性名拒绝（`LI-CFG-0003`）与未声明特性引用拒绝（`LI-CFG-0002`）。
- 锁文件测试**应该**覆盖与清单不一致时拒绝构建且不自动改写、校验和不匹配、签名验证（默认开启）与目标描述哈希匹配。
- 审计测试**应该**验证权限摘要与签名者进入锁文件、构建来源证明与发布审计，并验证签名与供应链审计不存在付费限制。

### 9.2 验收检查脚本

```sh
python3 - <<'PY'
import re, sys
en = open('docs/manifest/README.md', encoding='utf-8').read()
zh = open('docs/manifest/README.zh-CN.md', encoding='utf-8').read()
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
rc = 'REQ-MAN'
ac = 'AC-MAN'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 7
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
