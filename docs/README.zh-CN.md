---
title: 规范总索引
document_id: LI-SPEC-INDEX-001
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: zh-CN
---

# li 规范总索引

简体中文 | [English](README.md)

## 1. 目的与非目标

本索引登记 `docs/` 下的全部规范性文档，说明目录布局、文档元数据格式、规范用语与效力优先级，并给出阅读顺序与维护规则。

- **范围内**：文档清单与状态（§3）、目录与命名约定（§3.3）、阅读顺序（§4）、元数据格式（§2.2）、效力优先级（§1.1）。
- **非目标**：本索引不重复各规范的技术条款；条款解释以对应规范原文为准，里程碑实现记录见 `docs/quality/` 下的非规范文档。

### 1.1 规范效力与优先级

- 每个规范条目使用 RFC 2119 用语：**必须 / MUST**、**不得 / MUST NOT**、**应该 / SHOULD**、**可以 / MAY**。
- 冲突时的优先级：门禁（`gates`）> 语言规格 > 其他规范 > 本索引说明；基准数值以 `benchmarks` 为准；里程碑内容以 `gates` 为准。
- 标注为“非规范说明”或 `non-normative` 的段落只作解释、示例与验证指引，不新增要求，也不削弱其他条款。

- **REQ-INDEX-01**：新增或修改规范文档**必须**在本索引 §3 登记文档 ID、主题、中英文链接与状态。
- **REQ-INDEX-02**：本索引**不得**引入具体技术条款；技术规则以 §3 所列文档为准。

## 2. 术语引用

### 2.1 规范用语与术语

术语以[术语表](glossary/README.zh-CN.md)为准；`必须`、`不得`、`应该`、`可以` 按该表 §2.1 解释。本索引使用的局部术语如下：

| 中文 | English | 含义 |
|---|---|---|
| 规范文档 | specification document | 以 YAML 元数据开头、声明是否具有规范效力的 Markdown 文档。 |
| 规范性 | normative | 使用 RFC 2119 用语、对实现或验收具有约束力的内容。 |
| 非规范说明 | non-normative | 仅作解释、示例、理由说明或验证指引的内容，不新增要求。 |
| 里程碑 | milestone | 按顺序推进的交付阶段 M0–M10，出口条件由门禁定义。 |
| 门禁 | gate | 里程碑完成前必须满足并留存证据的验收条件。 |
| 文档元数据 | front matter | 文档开头的 YAML 头部，声明标题、文档 ID、状态、里程碑、版本与语言。 |

### 2.2 文档元数据

每份规范文档以 YAML 头部开始，字段定义遵循 `AGENTS.md` R10：

| 字段 | 取值 | 作用 |
|---|---|---|
| `title` | 标题文本 | 人类可读标题；中文版与英文版分别使用本语言标题。 |
| `document_id` | `LI-SPEC-<AREA>-<NNN>` | 文档唯一标识。 |
| `status` | `draft`、`frozen`、`stable`、`superseded` | 规范生命周期状态。 |
| `milestone` | `M0`–`M10` | 引入该规范的里程碑。 |
| `spec_version` | 语义化版本号 | 规范版本，与文档引入里程碑对应。 |
| `normative` | `true` 或 `false` | 是否具有规范效力。 |
| `language` | `zh-CN` 或 `en` | 文档语言。 |

### 2.3 相关规范

- [术语表](glossary/README.zh-CN.md)：术语基准与 RFC 2119 约定。
- [门禁规范](gates/README.zh-CN.md)：里程碑出口条件与证据格式。
- [诊断规范](diagnostics/README.zh-CN.md)与[错误码注册表](diagnostics/codes.zh-CN.md)：诊断格式、稳定错误码与退出码。

## 3. 接口契约

### 3.1 目录与命名约定（REQ-INDEX-10）

- 单一目录树 `docs/`；每个模块一个子目录，模块文档以 `README.md`（英文）与 `README.zh-CN.md`（中文）成对存放。
- 其他文档以 `<name>.en.md` 与 `<name>.zh-CN.md` 成对；`README.en.md` 这一名称**不得**出现。
- 文档中指向另一语言的链接指向同目录的配对文件；跨模块链接使用相对路径。
- 里程碑记录位于 `docs/quality/`，为非规范文档（`normative: false`）。

- **REQ-INDEX-11**：规范文档**必须**以 `README.md`/`README.zh-CN.md` 或 `<name>.en.md`/`<name>.zh-CN.md` 成对存在。
- **REQ-INDEX-12**：文档内部的相对链接**必须**解析到存在的文件；不允许指向已删除的旧目录。

### 3.2 规范文档清单（REQ-INDEX-13）

| 文档 ID | 主题 | 中文版 | English | 状态 |
|---|---|---|---|---|
| LI-SPEC-GLOSSARY-001 | 术语表 | [glossary/README.zh-CN.md](glossary/README.zh-CN.md) | [glossary/README.md](glossary/README.md) | frozen |
| LI-SPEC-LANG-000 | 语言规格总览与索引 | [language/README.zh-CN.md](language/README.zh-CN.md) | [language/README.md](language/README.md) | frozen |
| LI-SPEC-LANG-010 | 词法与记号 | [language/01-lexical.zh-CN.md](language/01-lexical.zh-CN.md) | [language/01-lexical.en.md](language/01-lexical.en.md) | frozen |
| LI-SPEC-LANG-020 | 语法与文法 | [language/02-grammar.zh-CN.md](language/02-grammar.zh-CN.md) | [language/02-grammar.en.md](language/02-grammar.en.md) | frozen |
| LI-SPEC-LANG-030 | 类型系统 | [language/03-types.zh-CN.md](language/03-types.zh-CN.md) | [language/03-types.en.md](language/03-types.en.md) | frozen |
| LI-SPEC-LANG-040 | 所有权、借用与内存模型 | [language/04-memory.zh-CN.md](language/04-memory.zh-CN.md) | [language/04-memory.en.md](language/04-memory.en.md) | frozen |
| LI-SPEC-LANG-050 | 并发与原子 | [language/05-concurrency.zh-CN.md](language/05-concurrency.zh-CN.md) | [language/05-concurrency.en.md](language/05-concurrency.en.md) | frozen |
| LI-SPEC-LANG-060 | 错误处理、panic 与分配失败 | [language/06-errors.zh-CN.md](language/06-errors.zh-CN.md) | [language/06-errors.en.md](language/06-errors.en.md) | frozen |
| LI-SPEC-LANG-070 | 泛型、trait、宏与编译期求值 | [language/07-generics-traits-macros.zh-CN.md](language/07-generics-traits-macros.zh-CN.md) | [language/07-generics-traits-macros.en.md](language/07-generics-traits-macros.en.md) | frozen |
| LI-SPEC-LANG-080 | FFI、ABI 与系统边界 | [language/08-ffi.zh-CN.md](language/08-ffi.zh-CN.md) | [language/08-ffi.en.md](language/08-ffi.en.md) | frozen |
| LI-SPEC-LANG-090 | 数值、字符串、反射与序列化 | [language/09-numerics-strings.zh-CN.md](language/09-numerics-strings.zh-CN.md) | [language/09-numerics-strings.en.md](language/09-numerics-strings.en.md) | frozen |
| LI-SPEC-LANG-100 | 模块、可见性与入口 | [language/10-modules-entry.zh-CN.md](language/10-modules-entry.zh-CN.md) | [language/10-modules-entry.en.md](language/10-modules-entry.en.md) | frozen |
| LI-SPEC-LANG-110 | 目标配置与条件编译 | [language/11-conditional-compilation.zh-CN.md](language/11-conditional-compilation.zh-CN.md) | [language/11-conditional-compilation.en.md](language/11-conditional-compilation.en.md) | frozen |
| LI-SPEC-BILINGUAL-001 | 双语规范 | [bilingual/README.zh-CN.md](bilingual/README.zh-CN.md) | [bilingual/README.md](bilingual/README.md) | frozen |
| LI-SPEC-DOMAINS-001 | 全领域覆盖矩阵 | [domains/README.zh-CN.md](domains/README.zh-CN.md) | [domains/README.md](domains/README.md) | frozen |
| LI-SPEC-TARGETS-001 | 平台与架构 Tier 矩阵 | [targets/README.zh-CN.md](targets/README.zh-CN.md) | [targets/README.md](targets/README.md) | frozen |
| LI-SPEC-BENCH-001 | 性能、编译速度与内存基准（第一版） | [benchmarks/README.zh-CN.md](benchmarks/README.zh-CN.md) | [benchmarks/README.md](benchmarks/README.md) | frozen |
| LI-SPEC-DIAG-001 | 诊断规范 | [diagnostics/README.zh-CN.md](diagnostics/README.zh-CN.md) | [diagnostics/README.md](diagnostics/README.md) | frozen |
| LI-SPEC-DIAG-002 | 错误码注册表 | [diagnostics/codes.zh-CN.md](diagnostics/codes.zh-CN.md) | [diagnostics/codes.en.md](diagnostics/codes.en.md) | frozen |
| LI-SPEC-MANIFEST-001 | 清单与锁文件总览 | [manifest/README.zh-CN.md](manifest/README.zh-CN.md) | [manifest/README.md](manifest/README.md) | frozen |
| LI-SPEC-MANIFEST-010 | `li.toml` 规范 | [manifest/li-toml.zh-CN.md](manifest/li-toml.zh-CN.md) | [manifest/li-toml.en.md](manifest/li-toml.en.md) | frozen |
| LI-SPEC-MANIFEST-020 | 锁文件规范 | [manifest/lockfile.zh-CN.md](manifest/lockfile.zh-CN.md) | [manifest/lockfile.en.md](manifest/lockfile.en.md) | frozen |
| LI-SPEC-PERM-001 | 权限模型 | [permissions/README.zh-CN.md](permissions/README.zh-CN.md) | [permissions/README.md](permissions/README.md) | frozen |
| LI-SPEC-GATES-001 | M0–M10 验收门禁 | [gates/README.zh-CN.md](gates/README.zh-CN.md) | [gates/README.md](gates/README.md) | frozen |
| LI-SPEC-LINKER-001 | 目标文件格式与链接器规范 | [linker/README.zh-CN.md](linker/README.zh-CN.md) | [linker/README.md](linker/README.md) | frozen |
| LI-SPEC-STDLIB-001 | C 标准库与 POSIX 兼容层规范 | [stdlib/README.zh-CN.md](stdlib/README.zh-CN.md) | [stdlib/README.md](stdlib/README.md) | frozen |

里程碑实现记录（非规范）见 [quality/README.zh-CN.md](quality/README.zh-CN.md)。

## 4. 流程

1. 先读术语表与门禁，再按 §3.2 的顺序进入语言规格（01–11），随后读双语、领域、目标、基准、诊断、清单、权限、链接器与标准库规范。
2. 按角色查阅（非规范说明）：

| 角色 | 建议起点 | 后续阅读 |
|---|---|---|
| 编译器/运行时实现者 | 语言规格（01–11） | 双语、诊断、权限、门禁 |
| 包管理与工具链实现者 | 清单与锁文件、权限 | 诊断、目标、领域 |
| 规范评审与审计人员 | 术语表、门禁 | 全部规范与错误码注册表 |

3. 修改规范时，同步修改中英文配对文件，并在本索引 §3.2 更新状态；里程碑证据记录到 `docs/quality/`。

- **REQ-INDEX-40**：规范变更**必须**在同一提交内同步中英文配对文件与本索引登记；里程碑记录按[门禁规范](gates/README.zh-CN.md)的证据格式保存。

## 5. 错误码

本索引不定义错误码。规范正文引用的稳定错误码均登记在[错误码注册表](diagnostics/codes.zh-CN.md)；未登记的错误码不得出现在发布构建中。

- **ERR-INDEX-01**：索引或文档引用未登记错误码**必须**视为门禁失败。

## 6. 权限

本索引不授予任何权限；权限种类与强制方式以[权限模型](permissions/README.zh-CN.md)为准。

- **REQ-INDEX-60**：本索引条款**不得**被解释为授予文件、网络、进程或环境变量访问权限。

## 7. 量化指标

| 指标 | 目标 | 测量方法 | 样本量 | 口径 | 回退条件 |
|---|---|---|---|---|---|
| 文档登记完整性 | §3.2 登记的每个文档均存在且成对 | 运行 §9 脚本 | 全量条目 | 精确计数 | 任一缺失即失败 |
| 链接有效性 | 所有相对链接可解析 | 运行 `scripts/check_docs.py` | 全量文档 | 解析失败计数为 0 | 存在死链即失败 |
| 禁用措辞 | 禁词计数为 0 | 运行 `scripts/check_docs.py` | 全量文档 | 精确计数 | 非 0 即失败 |

- **BENCH-INDEX-01**：登记文档数的分母为中英文各自条目数，测量为 §9 脚本；样本为全量条目，回退为不一致即失败。

## 8. 兼容版本

- 本索引冻结于 M0（`spec_version: 0.1.0`）；规范版本随里程碑推进，M0=0.1.0，M10=1.0.0。
- 文档元数据字段与目录约定在 1.0.0 前保持稳定；变更**必须**同步修改中英文文档与[门禁规范](gates/README.zh-CN.md)。
- **REQ-INDEX-80**：目录或命名变更**必须**在同一次提交内修复全部受影响的链接，并重跑 §9 脚本。

## 9. 验收用例

| 用例 | 类型 | 测试 | 通过标准 |
|---|---|---|---|
| AC-INDEX-01 | 自动化脚本 | 运行本节脚本核对中英标题深度与条款 ID | 输出 `ok=True` |
| AC-INDEX-02 | 自动化脚本 | 检查 §3.2 登记的每个链接可达且配对文件存在 | 缺失 0 个 |
| AC-INDEX-03 | 明确测试项 | 运行 `scripts/check_docs.py` | 0 error / 0 warning |

```sh
python3 - <<'PY'
import re, sys
en = open('docs/README.md', encoding='utf-8').read()
zh = open('docs/README.zh-CN.md', encoding='utf-8').read()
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
ok = (ids(en, 'REQ-INDEX') == ids(zh, 'REQ-INDEX') and len(ids(en, 'REQ-INDEX')) == 9
      and ids(en, 'AC-INDEX') == ids(zh, 'AC-INDEX') and heads(en) == heads(zh))
print(f"req={len(ids(en, 'REQ-INDEX'))}/{len(ids(zh, 'REQ-INDEX'))} "
      f"ac={len(ids(en, 'AC-INDEX'))}/{len(ids(zh, 'AC-INDEX'))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
