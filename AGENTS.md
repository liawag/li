# AGENTS.md — li 项目工作规程 / Working Rules for the li Project

> 本文件对在本仓库工作的一切代理（AI 代理与人类贡献者）具有强制约束力。
> This file is binding for every agent (AI agents and human contributors) working in this repository.

---

## 1. 开工前必读 / Read Before Starting

1. **先读 `笔记.md`**。它包含当前里程碑、当前状态、已定案决策、待办与风险；其顶部“当前状态”是进度的唯一权威。 / **Read `笔记.md` first.** It holds the current milestone, status, settled decisions, to-do list, and risks; its top "Current Status" section is the single source of truth for progress.
2. 再读 `docs/gates/README.zh-CN.md`（或英文版 `docs/gates/README.md`）确认当前里程碑的出口门禁。 / Then read `docs/gates/README.zh-CN.md` (or the English edition `docs/gates/README.md`) to confirm the exit gates of the current milestone.
3. 工作结束时**必须更新 `笔记.md`**：追加本次变更、决策、验证证据、下一步。只追加，不删除历史；若必须更正旧条目，追加一条“更正”并注明原条目。 / **You MUST update `笔记.md`** when finishing work: append what changed, decisions, verification evidence, and next steps. Append only, never delete history; if an old entry must be corrected, append a "correction" entry referencing it.

---

## 2. 强制规则 / Mandatory Rules

### R1 里程碑顺序 / Milestone Order
按 M0 → M1 → … → M10 顺序推进，一次只做一个 M；完成并通过该 M 的出口门禁后才进入下一个。不得跳 M，不得用“后续补”规避门禁。 / Advance strictly in order M0 → M1 → … → M10, one milestone at a time; enter the next only after the current milestone's exit gates pass. Never skip a milestone and never waive a gate with a promise to "fix it later".

### R2 单一文档树内的成对双语文档 / Paired Bilingual Documents in a Single Tree
- 全部文档集中存放在单一 `docs/` 树内，**不按里程碑或语言分目录**（没有 `m0/`、`en/`、`zh-CN/` 子目录）。每个模块一个子目录，模块文档成对存放：`README.md`（英文）与 `README.zh-CN.md`（中文）；其他文档成对为 `<name>.en.md` 与 `<name>.zh-CN.md`（例如 `docs/language/01-lexical.en.md` ↔ `docs/language/01-lexical.zh-CN.md`）。`README.en.md` 这一名称**不得**出现。 / All documents live in a single `docs/` tree, **never split into milestone or language folders** (no `m0/`, `en/`, or `zh-CN/` subdirectories). Each module is a subdirectory whose documents are paired: `README.md` (English) with `README.zh-CN.md` (Chinese), and other documents as `<name>.en.md` with `<name>.zh-CN.md` (e.g. `docs/language/01-lexical.en.md` ↔ `docs/language/01-lexical.zh-CN.md`). The name `README.en.md` **MUST NOT** appear.
- 同一目录下的成对文件语义逐条对等；同一提交内同时新增或同时修改；缺任一语言视为交付缺陷。 / The paired files in the same directory are clause-for-clause equivalent; both are added or modified in the same commit; a missing language is a delivery defect.
- 链接、锚点、表格列、错误码、示例必须一一对应；跨语言链接指向同目录的配对文件。 / Links, anchors, table columns, error codes, and examples must correspond one-to-one; cross-language links point to the paired file in the same directory.
- 里程碑记录位于 `docs/quality/`，为成对文件：`docs/quality/m0.en.md` ↔ `docs/quality/m0.zh-CN.md`（`normative: false`）。 / Milestone records live in `docs/quality/` as paired files: `docs/quality/m0.en.md` ↔ `docs/quality/m0.zh-CN.md` (`normative: false`).
- `笔记.md` 与 `AGENTS.md` 在单文件内按“中文段 + English section”并列书写。 / `笔记.md` and `AGENTS.md` are written as paired Chinese and English blocks inside one file.
- 例外：仓库根目录入口为 `README.md`（英文，GitHub 默认展示）与 `README.zh-CN.md`（简体中文），两者互为语言切换入口。 / Exception: the repository root entry is `README.md` (English, GitHub's default view) and `README.zh-CN.md` (Simplified Chinese), each linking to the other.

### R3 代码注释双语 / Bilingual Code Comments
所有源码（C、li、脚本）的注释必须同时给出简体中文与 English，推荐相邻两行：

```c
/* 中文：分配器返回的内存由调用方负责释放。 */
/* English: Memory returned by the allocator is owned by the caller. */
```

一个注释块内两种语言缺一不可；注释掉的旧代码不要求翻译，但不得留下无法解释的注释。 / Both languages are required in each comment block; commented-out legacy code need not be translated, but no unexplained comments may remain.

### R4 禁用措辞 / Forbidden Wording
文档正文、提交信息与注释中不得出现“企-业-级”（三字连写，此处刻意断开）一类的营销标签；直接陈述事实、指标、约束与验收方法。 / Never use the marketing label formed by the three characters "企"+"业"+"级" (deliberately broken here) in document bodies, commit messages, or comments; state facts, metrics, constraints, and verification methods directly.

### R5 原生执行，禁止虚拟机 / Native Execution, No Virtual Machine
- li **严格禁止**以虚拟机（VM）或字节码虚拟机作为执行模型或交付物：不提供 VM 运行时、不生成 VM 字节码交付物、不使用虚拟机做沙箱或验收环境。 / li **strictly forbids** virtual machines (VMs) or bytecode virtual machines as an execution model or deliverable: no VM runtime is offered, no VM bytecode is shipped as a deliverable, and VMs are never used as sandboxes or acceptance environments.
- 所有 li 程序**必须**直接编译为原生二进制（编译器、后端、目标文件格式、链接器、启动代码、最小运行时全自研）。 / Every li program **MUST** be compiled directly to native binaries (compiler, backend, object format, linker, startup code, and minimal runtime are all self-built).
- M3 定案中的自研 IR + 解释器/字节码**仅**作为开发期语义冒烟与测试的内部工具，不得进入交付运行时，不得成为任何目标的执行方式；这一点不构成 VM。 / The self-built IR + interpreter/bytecode in the M3 decision is **only** an internal development-time tool for semantic smoke tests and testing; it must not enter the delivered runtime or become the execution mode of any target, and does not constitute a VM.
- 过程宏、构建扩展、脚本、插件等不受信任代码的隔离依靠能力式权限与非虚拟机的沙箱机制（受限进程、受限系统调用、资源上限、权限显式授予），不得引入 VM。 / Isolation of untrusted code such as procedural macros, build extensions, scripts, and plugins relies on capability-based permissions and non-VM sandboxing (restricted processes, restricted system calls, resource caps, explicitly granted capabilities); VMs must not be introduced.
- 正式验收与性能基准在对应基准机上直接执行并记录机器配置：M5 与 M10 均为 4 核/8GB 基准机。 / Formal acceptance and performance benchmarks run directly on the designated host with the machine configuration recorded: the 4-core/8GB benchmark host for both M5 and M10.

### R6 机器分工 / Machine Roles (Final, Option C)
| 角色 Role | 规格 Spec | 用途 Use |
|---|---|---|
| 基准机（本地开发/功能验收机） Benchmark host (local dev & functional acceptance) | 4 核 / 8GB | 日常开发、M0–M10、单元/集成测试、小项目冒烟、功能验收；直接执行 M5 与 M10 的性能、编译速度（100 万行冷编译 ≤5 秒、增量 <100ms）与编译内存（峰值 RSS ≤0.5GB）正式门禁 / daily dev, M0–M10, unit/integration tests, small smoke tests, functional acceptance; directly executes formal M5 and M10 performance, compile-speed (1M-line cold compile ≤5s, incremental <100ms), and compile-memory (peak RSS ≤0.5GB) gates |
| GitHub Actions 标准 runner Standard runner | 4 vCPU / 16GB | PR CI、差分/模糊/诊断/崩溃测试、Tier 矩阵分片、性能回归记录、发布产物 / PR CI, differential/fuzz/diagnostic/crash tests, Tier matrix shards, perf regression records, release artifacts |
| 最低设备线 Minimum device line | 1 核 / 512MB | 验证不 OOM、可降级、分配失败可恢复 / prove no-OOM, graceful degradation, recoverable allocation failure |

M5 与 M10 的正式验收均在 4 核/8GB 基准机上直接执行，编译超过 5 秒或峰值内存超过 0.5GB 视为严重不合格；GitHub Actions 记录目标差距但不阻塞。 / Formal M5 and M10 acceptance both run directly on the 4-core/8GB benchmark host; compile time over 5 seconds or peak memory over 0.5GB is a severe failure; GitHub Actions records the gap without blocking.

### R7 诚实报告 / Honest Reporting
未实际执行的命令、测试、基准不得声称通过。每项声明附证据（命令、输出、文件、时间）或标注“未验证”。 / Never claim a command, test, or benchmark passed unless it actually ran. Attach evidence (command, output, file, time) to every claim or mark it "unverified".

### R8 硬约束不可擅改 / No Unilateral Changes to Hard Constraints
原始定案中的硬约束、数字指标、里程碑内容、许可证模式不得擅自修改。发现冲突或不可行时，在 `笔记.md` 记录“发现 + 选项 + 建议”，状态标为“待确认”，并继续不依赖该决定的工作。 / Never change hard constraints, numeric targets, milestone contents, or the licensing model on your own. When a conflict or infeasibility appears, log "finding + options + recommendation" in `笔记.md` with status "pending confirmation" and continue work that does not depend on the decision.

### R9 规范用语 / Normative Language
规范文档使用 RFC 2119 风格：**必须/MUST**（绝对要求）、**不得/MUST NOT**、**应该/SHOULD**（可偏离但须记录理由）、**可以/MAY**（可选）。 / Normative documents follow RFC 2119 style: **必须/MUST**, **不得/MUST NOT**, **应该/SHOULD** (deviation requires a recorded reason), **可以/MAY**.

### R10 文档元数据 / Document Metadata
每份规范文档以如下头部开始（英文版同样字段，值为英文）： / Every specification document starts with this header (the English edition uses the same fields with English values):

```yaml
---
title: <标题>
document_id: LI-SPEC-<AREA>-<NNN>
status: draft | frozen | stable | superseded
milestone: M0
spec_version: 0.1.0
normative: true | false
language: zh-CN | en
---
```

### R11 提交与分支 / Commits and Branches
- 提交信息以里程碑开头，双语一行：`M0: 新增 X 规范 / add X spec`。 / Commit messages start with the milestone and are bilingual on one line: `M0: 新增 X 规范 / add X spec`.
- 每个 M 完成时打语义版本标签 `v<版本>`（M0=`v0.1.0`、M1=`v0.2.0`、…、M9=`v0.10.0`、M10=`v1.0.0`）。 / Tag each completed milestone with a semantic version `v<version>` (M0=`v0.1.0`, M1=`v0.2.0`, …, M9=`v0.10.0`, M10=`v1.0.0`).
- 不提交构建产物、密钥、个人路径；不重写已推送的历史。 / Never commit build artifacts, keys, or personal paths; never rewrite pushed history.

### R12 安全与权限 / Safety and Capability
编译器与工具链不得执行未经权限声明的 IO 或进程；任何新增能力必须同时更新 `docs/permissions/`。 / The compiler and toolchain must not perform undeclared IO or spawn processes; every new capability must be reflected in `docs/permissions/`.

---

## 3. 仓库地图 / Repository Map

| 路径 Path | 内容 Contents |
|---|---|
| `AGENTS.md`, `笔记.md` | 工作规程与实时笔记 / working rules and live notes |
| `docs/<模块>/` | 文档单树中的规范模块（成对 `.en.md`/`.zh-CN.md`，模块入口为 `README.md`/`README.zh-CN.md`）：语言、双语、领域、目标、基准、诊断、清单、权限、门禁、术语 / specification modules in the single docs tree (paired `.en.md`/`.zh-CN.md`; module entry `README.md`/`README.zh-CN.md`): language, bilingual, domains, targets, benchmarks, diagnostics, manifest, permissions, gates, glossary |
| `docs/quality/` | 非规范里程碑记录（`m0.en.md`/`m0.zh-CN.md` 等成对文件） / non-normative milestone records (paired files such as `m0.en.md`/`m0.zh-CN.md`) |
| `src/`, `include/` | M1 起的 C11/C17 编译器本体 / C11/C17 compiler body from M1 |
| `libs/` | M8 起的 li 官方库（`libs/<总分类>/<子分类>/<包名>/li.toml + src/`） / official li libraries from M8 |
| `tools/` | M8 起工具链：`li-lsp`、`li-dap`、`li-fmt`、`li-lint`、`li-doc` / toolchain tools from M8 |
| `tests/`, `benchmarks/` | 测试与基准 / tests and benchmarks |
| `scripts/` | 仓库脚本（非产品运行路径） / repository scripts (not product runtime path) |
| `.github/workflows/` | GitHub Actions / CI |

---

## 4. 文档写作要求 / Documentation Requirements

- 精确、可验收：每条规范可被测试、审计或评审。 / Precise and verifiable: every rule can be tested, audited, or reviewed.
- 不写空泛承诺；数字必须标注口径（机器、线程、缓存、样本）。 / No vague promises; every number states its basis (machine, threads, cache, sample).
- 中英术语首次出现时给出另一语言；术语以 `docs/glossary/` 为准。 / On first use give the other language for each term; `docs/glossary/` is authoritative.
- 修改规范时同步更新受影响的矩阵、门禁、错误码与 `笔记.md`。 / When a spec changes, update affected matrices, gates, error codes, and `笔记.md` together.

---

## 5. 完成定义 / Definition of Done (every task)

1. 受影响的成对文档均已更新且内容对等。 / All affected document pairs updated and equivalent.
2. 受影响的规范条目自洽（无悬空引用、无死链）。 / Affected spec clauses are self-consistent (no dangling references or dead links).
3. `笔记.md` 已追加本次变更、证据与下一步。 / `笔记.md` appended with changes, evidence, next steps.
4. 如涉及可执行检查，给出实际执行的命令与结果。 / If executable checks apply, give the commands actually run and their results.
5. 提交信息符合 R11。 / Commit message follows R11.
