---
title: 诊断规范
document_id: LI-SPEC-DIAG-001
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: zh-CN
---

# 诊断规范

简体中文 | [English](README.md)

## 1. 目的与非目标

本规范定义 li 诊断（diagnostic）的错误码契约、结构化诊断对象、报告与恢复行为、工具输出格式及退出码。错误码是机器接口，消息文本是呈现层；完整错误码清单见[错误码注册表](codes.zh-CN.md)。

- **范围内**：适用于编译器前端与后端、`li check`、`li build` 及工具链（含 JSON/SARIF/LSP 输出）产生的全部诊断；规定错误码与类别的强制约束、诊断对象的最小字段、渲染语言选择、错误数量上限、确定性排序、隐私与双语要求、错误恢复与产物原子性、警告升级规则与工具退出码。
- **非目标**：不规定各错误码消息目录的具体措辞；不定义 JSON/SARIF/LSP 的完整模式。
- **读者**：编译器与工具链实现者、诊断消息目录与本地化维护者、测试用例作者、IDE/LSP 与 CI 集成方，以及审计与验收人员。

- **REQ-DIAG-01**：本规范**必须**适用于 §1 范围内产生的全部诊断；任何稳定诊断都**必须**遵守本规范的错误码、结构化字段与退出码契约。
- **REQ-DIAG-02**：本规范**不得**被解释为对消息措辞或 JSON/SARIF/LSP 完整模式的规定；措辞属于呈现层，输出模式只须携带 §3 规定的语义字段。

## 2. 术语引用

### 2.1 规范用语与外部术语

[术语表](../glossary/README.zh-CN.md)是术语基准：错误码（error code）、结构化诊断数据（structured diagnostic data）与诊断模板（diagnostic template）按该表定义；“诊断”等本模块局部术语见 §2.2。本规范使用 RFC 2119 用语（**必须 / MUST**、**不得 / MUST NOT**、**应该 / SHOULD**、**可以 / MAY**），含义按术语表 §2.1 解释。

### 2.2 本模块局部术语

| 中文 | English | 含义 |
|---|---|---|
| 诊断 | diagnostic | 编译器或工具输出的报告项，包含错误码、位置、消息与严重级别。 |
| 稳定错误码 | stable error code | 机器接口标识符，格式为 `LI-<CAT>-<NNNN>`（见 §3.1）。 |
| 类别 | category | 错误码中的 `<CAT>` 片段，表示诊断所属领域。 |
| 主要位置 | primary location | 诊断指向的文件、字节偏移、行、列。 |
| 严重级别 | severity | `error`、`warning` 或 `note`。 |
| 呈现层 | presentation layer | 面向人类的消息文本与渲染语言选择。 |
| 恢复 | recovery | 词法/语法错误后同步到安全边界并继续解析的行为。 |
| 截断提示 | truncation notice | 达到错误上限时说明诊断被截断的稳定提示。 |
| lint 警告 | lint warning | 默认不阻止构建、可被提升为错误的检查项。 |

- **REQ-DIAG-03**：本模块术语与术语表冲突时以术语表为准；§2.2 的局部术语只用于诊断模块内部，**不得**改变术语表中的规范定义。

### 2.3 相关规范

- 错误码完整清单：[错误码注册表](codes.zh-CN.md)
- 双语要求与文档注释：[双语规范](../bilingual/README.zh-CN.md)
- 语言规格中的错误语义：[语言规格 06-errors](../language/06-errors.zh-CN.md)
- 权限拒绝诊断：[权限模型](../permissions/README.zh-CN.md)
- 里程碑验收门禁：[验收门禁](../gates/README.zh-CN.md)

## 3. 接口契约

### 3.1 错误码契约

- **REQ-DIAG-04**：每个稳定诊断**必须**携带 `LI-<CAT>-<NNNN>` 错误码（见[错误码注册表](codes.zh-CN.md)）；错误码是机器接口，消息文本是呈现层。测试**不得**断言本地化消息，只断言错误码与结构化字段。
- **REQ-DIAG-05**：未登记的诊断码**不得**出现在发布构建中；新增诊断**必须**同时登记中英文注册表、消息目录与测试。
- **REQ-DIAG-06**：错误码格式、冻结与复用规则由[错误码注册表](codes.zh-CN.md) §3 定义；改变错误码含义**必须**走规范变更并记录于 `笔记.md`（流程见 §4.4）。

### 3.2 主要类别

主要类别及其含义如下；类别前缀的完整索引见[错误码注册表](codes.zh-CN.md) §3.2。

| 类别前缀 | 中文名称 | English 名称 | 范围 |
|---|---|---|---|
| `LI-LEX` | 词法 | lexical | 词法分析 |
| `LI-PARSE` | 语法 | syntax | 语法分析 |
| `LI-ATTR` | 属性 | attributes | 属性检查 |
| `LI-TYPE` | 类型 | types | 类型检查 |
| `LI-OWN` | 所有权 | ownership | 所有权检查 |
| `LI-BORROW` | 借用/生命周期 | borrows/lifetimes | 借用与生命周期检查 |
| `LI-CONC` | 并发/原子 | concurrency/atomics | 并发与原子操作 |
| `LI-ERR` | 异常 | exceptions | 异常与抛错规则 |
| `LI-PANIC` | 运行时 panic | runtime panic | 运行时 panic |
| `LI-MEM` | 分配器 | allocator | 分配器与内存 |
| `LI-FFI` | FFI/ABI | FFI/ABI | 外部函数接口与 ABI |
| `LI-TARGET` | 目标配置 | target configuration | 目标配置 |
| `LI-ARITH` | 算术/转换 | arithmetic/conversion | 算术与类型转换 |
| `LI-ENC` | 编码 | encoding | 文本编码 |
| `LI-SERDE` | 序列化 | serialization | 序列化与反序列化 |
| `LI-REFL` | 反射 | reflection | 反射与类型元数据 |
| `LI-TRAIT` | trait 实现 | trait impls | trait 实现检查 |
| `LI-MACRO` | 声明式宏 | declarative macros | 声明式宏 |
| `LI-PROC` | 过程宏 | procedural macros | 过程宏 |
| `LI-CTFE` | 编译期求值 | compile-time evaluation | 编译期求值 |
| `LI-MOD` | 模块/入口 | modules/entry | 模块与入口 |
| `LI-VIS` | 可见性 | visibility | 可见性检查 |
| `LI-NAME` | 名字解析 | name resolution | 名字解析 |
| `LI-CFG` | 条件编译 | conditional compilation | 条件编译与目标特性 |
| `LI-BILINGUAL` | 双语 | bilingual | 双语一致性检查 |
| `LI-LINT` | lint 警告 | lint warnings | lint 检查 |

注册表还登记清单、权限、锁文件与 `unsafe` 相关的补充前缀：`LI-MANIFEST`、`LI-PERM`、`LI-LOCK`、`LI-UNSAFE`。

- **REQ-DIAG-07**：稳定诊断的错误码类别段**必须**取自本节 26 个主要类别或上述 4 个已登记补充前缀；**不得**自造未登记类别。

### 3.3 诊断对象字段

- **REQ-DIAG-08**：诊断对象**必须**至少包含：稳定错误码、主要位置（文件、字节偏移、行、列）、消息文本（中文与 English 各一份）、严重级别（`error`/`warning`/`note`）、可选标签与帮助文本、可选修复建议、可选关联位置。

### 3.4 渲染语言

- **REQ-DIAG-09**：人类可读渲染由 `--lang zh-CN|en` 选择语言；`--bilingual` 同时输出两种语言；机器可读输出使用稳定 ASCII 键名与枚举值。

### 3.5 机器可读输出

- **REQ-DIAG-10**：JSON/SARIF/LSP 输出每条诊断**必须**携带完整错误码、位置与双语消息字段；LSP 的 `code` 字段使用稳定错误码字符串。

### 3.6 退出码

- **REQ-DIAG-11**：`li check` 退出码：0 = 无错误（可有警告）、1 = 有错误、2 = 用法或 IO/内部错误。`li build` 仅在无错误时写出产物并返回 0。

## 4. 流程

### 4.1 错误恢复与产物原子性

- **REQ-DIAG-12**：词法/语法错误后解析器**必须**同步到安全边界并继续；失败阶段**不得**产生部分输出产物（可执行文件、目标文件、缓存条目）。

### 4.2 错误上限与确定性排序

- **REQ-DIAG-13**：同一次编译中，首错之后**必须**继续报告可独立发现的后续错误，直到达到默认错误上限 100；达到上限时**必须**以稳定提示说明截断，不静默丢弃。
- **REQ-DIAG-14**：诊断顺序**必须**确定：按文件路径字节序、再按位置、再按错误码排序；并行编译**不得**改变最终诊断顺序。

### 4.3 警告与 lint 升级

- **REQ-DIAG-15**：警告默认不阻止构建；`@deny(name)` 或构建档位可将指定 lint 升级为错误；发布库默认启用相应严格检查（见[双语规范](../bilingual/README.zh-CN.md)与语言规格）。

### 4.4 呈现层稳定与变更步骤

诊断文本是呈现层。变更按以下步骤执行：

1. 判断变更是否仅修改措辞：仅修改措辞时不改变错误码，也不修改注册表。
2. 新增或改变错误码时，按[错误码注册表](codes.zh-CN.md) §4 流程同步更新中英文注册表、消息目录与测试。
3. 改变已冻结错误码的含义时，按 `AGENTS.md` R8 记录规范变更并等候决定后再实施。
4. 运行 §9 的验收用例；任何失败都阻止合并。

- **REQ-DIAG-16**：修改诊断措辞**不得**改变错误码；改变错误码含义**必须**走规范变更并记录于 `笔记.md`。
- **REQ-DIAG-17**：新增诊断或改变错误码含义的变更**必须**在同一变更中同时更新中英文注册表、消息目录与测试。

## 5. 错误码

### 5.1 错误行为汇总

下表汇总 §3–§4 规定的错误行为，便于实现与验收核对；各条要求以正文条款为准。

| ID | 条件 | 规定行为 | 接口 |
|---|---|---|---|
| ERR-DIAG-01 | 首次错误之后仍有可独立发现的错误 | 继续报告，直到默认错误上限 100（REQ-DIAG-13） | 编译器 / `li check` |
| ERR-DIAG-02 | 达到默认错误上限 100 | 输出稳定截断提示，不静默丢弃（REQ-DIAG-13） | 诊断流 |
| ERR-DIAG-03 | 词法/语法错误 | 解析器同步到安全边界并继续（REQ-DIAG-12） | 解析器 |
| ERR-DIAG-04 | 任一阶段失败 | 不产生部分可执行文件、目标文件或缓存条目（REQ-DIAG-12） | 构建流水线 |
| ERR-DIAG-05 | 仅有警告 | `li check` 返回 0；警告默认不阻止构建（REQ-DIAG-11、REQ-DIAG-15） | `li check` / `li build` |
| ERR-DIAG-06 | 存在错误 | `li check` 返回 1；`li build` 不写出产物且不返回 0（REQ-DIAG-11） | `li check` / `li build` |
| ERR-DIAG-07 | 用法、IO 或内部错误 | `li check` 返回 2（REQ-DIAG-11） | CLI |
| ERR-DIAG-08 | 不可见项访问 | 只报告“不可见或不存在”，不泄露存在细节（REQ-DIAG-19） | `LI-VIS-*` 诊断 |
| ERR-DIAG-09 | 路径出现在诊断中 | 使用相对路径或映射后的虚拟路径，不暴露宿主绝对路径（REQ-DIAG-19） | 全部诊断 |
| ERR-DIAG-10 | 并行编译 | 最终诊断顺序仍按文件路径字节序、位置、错误码确定（REQ-DIAG-14） | 编译器 |
| ERR-DIAG-11 | 发布构建出现未登记诊断码 | 不得发生；必须改用已登记错误码（REQ-DIAG-05） | 编译器 / 工具链 |

### 5.2 错误码注册表

完整列表见[错误码注册表](codes.zh-CN.md)。M0 冻结条目覆盖正文引用的全部错误码；M1 试点实现新增的诊断码（如 `LI-PARSE-0003`…`0013`、`LI-TYPE-0001`…`0005`）已登记。注册表同时包含 `LI-MANIFEST-*`、`LI-PERM-*`、`LI-LOCK-*` 与 `LI-UNSAFE-*` 条目及其登记里程碑说明。

- **REQ-DIAG-18**：正文引用的每个具体 `LI-<CAT>-<NNNN>` 错误码**必须**已登记在[错误码注册表](codes.zh-CN.md)；新增或改变错误码时，正文引用与中英文注册表**必须**同步一致。

## 6. 权限

本节规定诊断输出的隐私边界与双语可见性；能力授予、能力式权限与沙箱边界归[权限模型](../permissions/README.zh-CN.md)所有。

- **REQ-DIAG-19**：诊断**不得**泄露不可见项的存在细节（`LI-VIS-*` 只报告“不可见或不存在”）；**不得**暴露宿主绝对路径（使用相对路径或映射后的虚拟路径）。
- **REQ-DIAG-20**：源码片段按原样显示、不翻译；标签、帮助、修复说明、文档链接标题**必须**双语（见[双语规范](../bilingual/README.zh-CN.md)）。
- 诊断的产生、输出与渲染**不得**改变任何权限状态；本模块不定义权限拒绝错误码，权限拒绝诊断见[权限模型](../permissions/README.zh-CN.md)。

## 7. 量化指标

本节只规定可测量检查，不定义性能、延迟或吞吐阈值。以下检查为确定的行为约束，测量结果与硬件无关，故 P50/P95/P99 分位数与置信区间不适用；涉及运行实现的检查在 4 核/8GB 基准机或同等环境执行，复现命令见 §9。

| 检查项 | 通过标准 | 测量方法 | 样本 | 硬件 | 统计口径 | 回退条件 |
|---|---|---|---|---|---|---|
| 默认错误上限 | 首错后继续报告，至多 100 条，达到上限时输出稳定截断提示 | 分别编译含 100、101、150 个可独立发现错误的输入，运行 `li check`，计数 error 诊断并检查截断提示 | 三种输入各运行 3 次 | 4 核/8GB 基准机 | 精确计数，不重采样 | 超过 100 条且无截断提示，或未满 100 条即停止报告，即门禁失败；当前实现未设置该上限，此项记为 TBD（阻塞原因：未实现截断逻辑） |
| 确定性排序 | 同一输入在串行与并行下诊断序列一致，且按路径字节序、位置、错误码排序 | 对多文件工程运行 20 次并逐行比较；并行实现可用时分别以 1 线程与 4 线程运行 | 8 个文件的工程 × 20 次 | 4 核/8GB 基准机 | 全量逐行相等 | 任一次顺序不同或违反排序键即门禁失败；并行编译未实现时仅验证串行确定性，并行部分记为 TBD（阻塞原因：当前无并行编译） |
| 退出码 | `li check` 返回 0/1/2 三态；`li build` 有错时不返回 0 且不写出产物 | 对合法输入、含错误输入、用法/IO 错误输入分别运行 `li check`；对含错误输入运行 `li build -o <out>` 并检查退出码与输出文件 | 每类输入 3 份，各运行 3 次 | 4 核/8GB 基准机 | 精确计数 | 任一退出码或产物状态不符即门禁失败 |
| 渲染与机器可读输出 | 人类可读输出按 `--lang zh-CN` 或 `--lang en` 选择语言、`--bilingual` 同时输出两种语言；JSON/SARIF/LSP 每条诊断携带完整错误码、位置与双语消息字段 | 分别以 `--lang zh-CN`、`--lang en`、`--bilingual` 运行 `li check` 并比对语言；对 JSON/SARIF/LSP 输出逐诊断检查字段与 LSP `code` | 3 类样例 × 2 语种 × 3 次 | 4 核/8GB 基准机 | 精确字段比对 | 字段缺失或语言不符即门禁失败；当前仅实现 `--lang` 的标记词切换，未实现 `--bilingual` 与 JSON/SARIF，双语消息字段未实现，此项记为 TBD（阻塞原因：CLI 选项与消息目录未提供） |
| 类别与引用完整 | 正文引用的具体错误码均已登记；类别前缀均在索引中 | AC-DIAG-01 与 AC-DIAG-02 脚本 | 两份 README 与两份注册表全文 | 与硬件无关 | 精确集合包含 | 出现未登记引用或未索引前缀即文档门禁失败 |
| 双语消息覆盖 | 每个登记错误码在消息目录有 zh-CN 与 en 两条文本 | 提取注册表代码并与消息目录条目比对 | 完整注册表 | 与硬件无关 | 精确覆盖 | 任一码缺任一语种即失败；消息目录尚未实现，此项记为 TBD（阻塞原因：当前消息为单语，尚无消息目录） |

## 8. 兼容版本

- `document_id` `LI-SPEC-DIAG-001` 在历次编辑中保持稳定，用于在文件路径或语言版本变化后唯一标识本文件；除 `title` 与 `language` 外，成对文首字段**必须**保持相等。
- 错误码格式 `LI-<CAT>-<NNNN>`、已冻结错误码的含义、§3.6 的退出码语义与 §4.2 的默认错误上限 100 构成跨版本兼容契约；新增只能使用未占用编号，改变须按 §4.4 执行。
- M1 试点实现的诊断码已纳入注册表；后续里程碑只新增或按 §4.4 记录变更，不重编号、不复用已冻结错误码。
- 本版的规范状态、里程碑与规范版本记录在文首元数据；历史版本以取代方式处理，不静默改写。

- **REQ-DIAG-21**：§3.6、§4.2 与已冻结错误码构成跨版本兼容契约，破坏性变更**必须**按 §4.4 记录为规范变更；**不得**静默改变其含义。

## 9. 验收用例

测试**应该**只断言错误码与结构化字段，不断言本地化消息文本（与 REQ-DIAG-04 一致）。消息目录检查**应该**验证每个登记错误码同时具有 `zh-CN` 与 `en` 文本；排序与并行测试**应该**覆盖并行编译输出与串行顺序一致；错误上限测试**应该**覆盖达到 100 条时的截断提示；退出码测试**应该**覆盖 `li check` 的 0/1/2 三态以及 `li build` 有错时不写出产物。上述测试**应该**在对应里程碑门禁中实际运行并记录证据（见[验收门禁](../gates/README.zh-CN.md)）。

| 用例 | 类型 | 测试 | 通过标准 |
|---|---|---|---|
| AC-DIAG-01 | 可执行命令 | 运行下方文档一致性脚本 | 输出 `req=21/21 err=11/11 cats=26/26 codes_ok=True ok=True` 且退出码为 0 |
| AC-DIAG-02 | 可执行命令 | 运行下方注册表一致性脚本 | 输出 `codes=132/132 prefixes=30/30 ... missing=0 unindexed=0 ok=True` 且退出码为 0 |
| AC-DIAG-03 | 明确测试项 | 用仓库保留措辞门禁扫描本模块四份文档，并解析其全部相对 Markdown 链接 | 禁用措辞 0 处命中、失效链接 0 条、无 Emoji |
| AC-DIAG-04 | 明确测试项 | 运行 `tests/run_diagnostics.sh`；对合法/错误/用法/IO 四类样例运行 `li check`；对错误样例运行 `li build -o <out>` | 负向样例全部通过；退出码依次为 0/1/2/2；`li build` 不返回 0 且不生成输出文件 |
| AC-DIAG-05 | 明确测试项（TBD） | 按 §7 构造错误上限、并行排序、双语消息与渲染/机器输出样本并运行检查 | 满足 §7 通过标准；当前实现未实现相应能力，阻塞原因与解除条件见 §7 |
| AC-DIAG-06 | 明确测试项 | 比较两份 README 的标题深度序列与成对文首字段 | 0 处不一致 |

```sh
python3 - <<'PY'
import re, sys
en = open('docs/diagnostics/README.md', encoding='utf-8').read()
zh = open('docs/diagnostics/README.zh-CN.md', encoding='utf-8').read()
def fm(text):
    out = {}
    for line in text.splitlines()[1:]:
        if line.strip() == '---':
            break
        if ':' in line:
            k, v = line.split(':', 1)
            out[k.strip()] = v.strip()
    return out
def ids(text, prefix):
    return sorted(set(re.findall(prefix + r'-\d+', text)))
def heads(text):
    depth, fenced = [], False
    for line in text.splitlines():
        if line.startswith('```'):
            fenced = not fenced
            continue
        if not fenced:
            m = re.match(r'^(#{1,6})\s', line)
            if m:
                depth.append(len(m.group(1)))
    return depth
cats_en = re.findall(r'^\| `(LI-[A-Z]+)` \|', en, re.M)
cats_zh = re.findall(r'^\| `(LI-[A-Z]+)` \|', zh, re.M)
reg = set(re.findall(r'^\| `(LI-[A-Z]+-\d{4})` \|', open('docs/diagnostics/codes.en.md', encoding='utf-8').read(), re.M))
cited_en = set(re.findall(r'LI-[A-Z]+-\d{4}', en))
cited_zh = set(re.findall(r'LI-[A-Z]+-\d{4}', zh))
fe, fz = fm(en), fm(zh)
paired = ('document_id', 'status', 'milestone', 'spec_version', 'normative')
ok = (ids(en, 'REQ-DIAG') == ids(zh, 'REQ-DIAG') and len(ids(en, 'REQ-DIAG')) == 21
      and ids(en, 'ERR-DIAG') == ids(zh, 'ERR-DIAG') and len(ids(en, 'ERR-DIAG')) == 11
      and len(cats_en) == len(cats_zh) == 26 and cats_en == cats_zh
      and all(fe.get(k) == fz.get(k) for k in paired)
      and heads(en) == heads(zh)
      and cited_en <= reg and cited_zh <= reg)
print(f"req={len(ids(en,'REQ-DIAG'))}/{len(ids(zh,'REQ-DIAG'))} "
      f"err={len(ids(en,'ERR-DIAG'))}/{len(ids(zh,'ERR-DIAG'))} "
      f"cats={len(cats_en)}/{len(cats_zh)} "
      f"codes_ok={cited_en <= reg and cited_zh <= reg} ok={ok}")
sys.exit(0 if ok else 1)
PY
```

```sh
python3 - <<'PY'
import re, sys
def read(path):
    return open(path, encoding='utf-8').read()
def rows(text):
    return re.findall(r'^\| `(LI-[A-Z]+-\d{4})` \| (.+?) \|\s*$', text, re.M)
def prefixes(text):
    return re.findall(r'^\| `(LI-[A-Z]+)` \|', text, re.M)
en = read('docs/diagnostics/codes.en.md')
zh = read('docs/diagnostics/codes.zh-CN.md')
er, zr = rows(en), rows(zh)
ec, zc = [c for c, _ in er], [c for c, _ in zr]
pe, pz = prefixes(en), prefixes(zh)
index = set(pe) | set(pz)
cited = set()
for path in ('docs/diagnostics/README.md', 'docs/diagnostics/README.zh-CN.md'):
    cited |= set(re.findall(r'LI-[A-Z]+-\d{4}', read(path)))
missing = sorted(cited - set(ec))
unindexed = sorted({c.rsplit('-', 1)[0] for c in ec} - index)
ok = (len(ec) == len(zc) == 132 and ec == zc
      and len(pe) == len(pz) == 30 and pe == pz
      and all(m.strip() for _, m in er + zr)
      and not missing and not unindexed)
print(f'codes={len(ec)}/{len(zc)} prefixes={len(pe)}/{len(pz)} '
      f'cited={len(cited)} missing={len(missing)} unindexed={len(unindexed)} ok={ok}')
sys.exit(0 if ok else 1)
PY
```
