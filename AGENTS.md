# AGENTS.md — li 项目工作规程 / Working Rules for the li Project

> 本文件对在本仓库工作的一切代理（AI 代理与人类贡献者）具有强制约束力。
> This file is binding for every agent (AI agents and human contributors) working in this repository.

## 1. 开工前必读 / Read Before Starting

1. 阅读 `docs/development/README.zh-CN.md` / `docs/development/README.md`，了解构建、测试、调试与发布命令。
2. 阅读 `docs/architecture/README.zh-CN.md` / `docs/architecture/README.md`，了解模块映射与当前实现边界。
3. 涉及规范变更时，阅读 `docs/specification/README.zh-CN.md` / `docs/specification/README.md` 中的相关模块与 `docs/development/gates.zh-CN.md`。
4. 完成工作后更新 `CHANGELOG.md`（用户可见变更）与受影响的成对文档；不得把进度流水账写入规范正文。

## 2. 强制规则 / Mandatory Rules

### R1 按门禁交付 / Gate-Based Delivery
交付必须满足 `docs/development/gates.zh-CN.md`（英文：`gates.en.md`）中的发布门禁。不得用“后续补”规避门禁，不得把未运行的检查声明为通过。 / Delivery must satisfy the release gates in `docs/development/gates.en.md` (Chinese: `gates.zh-CN.md`). Never waive a gate with a promise to fix it later, and never claim an unrun check as passed.

### R2 单一文档树内的成对双语文档 / Paired Bilingual Documents in a Single Tree
- 全部文档存放在单一 `docs/` 树内，不按语言分目录。文档成对存放：`README.md`（英文）与 `README.zh-CN.md`（中文）；其他文档为 `<name>.en.md` 与 `<name>.zh-CN.md`。`README.en.md` 不得出现。 / All documents live in a single `docs/` tree with no language subdirectories. Documents are paired as `README.md` (English) with `README.zh-CN.md` (Chinese), and `<name>.en.md` with `<name>.zh-CN.md`. `README.en.md` must not exist.
- 同一目录下的成对文件语义逐条对等；同一提交内同时新增或修改；缺任一语言视为缺陷。 / Paired files in the same directory are equivalent clause by clause; both are added or modified in the same commit; a missing language is a defect.
- 链接、标题层级、表格列、错误码、命令与数字一一对应；语言切换链接指向同目录的配对文件。 / Links, heading levels, table columns, error codes, commands, and numbers correspond one-to-one; language-switch links point to the paired file in the same directory.
- 根目录入口为 `README.md`（英文）与 `README.zh-CN.md`（中文）；社区文件使用 `CONTRIBUTING.md`/`CONTRIBUTING.zh-CN.md`、`SECURITY.md`/`SECURITY.zh-CN.md`、`CODE_OF_CONDUCT.md`/`CODE_OF_CONDUCT.zh-CN.md`。 / Root entries are `README.md` (English) and `README.zh-CN.md` (Chinese); community files use `CONTRIBUTING.md`/`CONTRIBUTING.zh-CN.md`, `SECURITY.md`/`SECURITY.zh-CN.md`, and `CODE_OF_CONDUCT.md`/`CODE_OF_CONDUCT.zh-CN.md`.

### R3 代码注释双语 / Bilingual Code Comments
源码（C、li、脚本）的注释必须同时给出简体中文与 English，推荐相邻两行；注释块内两种语言缺一不可。 / Comments in C, li, and scripts must give both Simplified Chinese and English, preferably on adjacent lines; both languages are required in each comment block.

### R4 措辞限制 / Wording
不使用营销式夸张措辞或空泛质量标签；直接陈述事实、约束、测量方法与证据。 / Do not use marketing superlatives or vague quality labels; state facts, constraints, measurement methods, and evidence directly.

### R5 原生执行，禁止虚拟机 / Native Execution, No Virtual Machine
- li 严格禁止以虚拟机（VM）或字节码虚拟机作为执行模型、交付物、沙箱或验收环境。 / li strictly forbids virtual machines (VMs) or bytecode virtual machines as an execution model, deliverable, sandbox, or acceptance environment.
- 所有 li 程序编译为原生二进制；编译器、后端、目标格式、链接器、启动代码与最小运行时均为自研。 / Every li program is compiled to native binaries; the compiler, backends, object format, linker, startup code, and minimal runtime are self-built.
- 自研 IR 与解释器仅作为开发期语义冒烟与测试工具，不进入交付运行时，也不构成任何目标的执行方式。 / The self-built IR and interpreter are development-time semantic smoke/test tooling only; they do not enter the delivered runtime or become an execution mode of any target.
- 不受信任代码的隔离依靠显式权限与原生的进程/系统调用边界，不引入 VM。 / Isolation of untrusted code relies on explicit permissions and a native process/syscall boundary, not a VM.

### R6 机器分工 / Machine Roles
| 角色 Role | 规格 Spec | 用途 Use |
|---|---|---|
| 基准机（本地开发/功能验收机） Benchmark host | 4 核 / 8GB | 日常开发、单元/集成测试、功能验收；在阈值确定后直接执行正式性能与编译门禁 / daily development, unit/integration tests, functional acceptance; executes formal performance and compile gates once thresholds are set |
| GitHub Actions 标准 runner | 4 vCPU / 16GB | PR CI、安装脚本检查、文档检查、构建与测试、发布产物 / PR CI, installer checks, documentation checks, build/test, release artifacts |
| 最低设备线 Minimum device line | 1 核 / 512MB | 验证不 OOM、可降级与分配失败可恢复 / verify no OOM, graceful degradation, recoverable allocation failure |

基准与门禁阈值未实测时标为 `TBD（缺少测量依据）`；正式门禁只在基准机上直接执行，CI 结果仅作回归记录。 / Unmeasured benchmark and gate thresholds are marked `TBD（缺少测量依据）`; formal gates run directly on the benchmark host, and CI results are regression records only.

### R7 诚实报告 / Honest Reporting
未实际执行的命令、测试、基准不得声称通过。每项声明附证据（命令、输出、文件）或标注“未验证”。 / Never claim a command, test, or benchmark passed unless it actually ran. Attach evidence (command, output, file) to every claim or mark it unverified.

### R8 硬约束不可擅改 / No Unilateral Changes to Hard Constraints
硬约束（原生执行边界、机器分工、许可证模式、错误码冻结规则）不得擅自修改。发现冲突或不可行时，在 `CHANGELOG.md` 或 ADR 中记录“发现 + 选项 + 建议”，标为待确认，并继续不依赖该决定的工作。 / Never change hard constraints (native execution boundary, machine roles, license model, error-code freezing) unilaterally. When a conflict appears, record "finding + options + recommendation" in `CHANGELOG.md` or an ADR as pending confirmation and continue work that does not depend on it.

### R9 规范用语 / Normative Language
规范文档使用 RFC 2119 风格：**必须/MUST**、**不得/MUST NOT**、**应该/SHOULD**（偏离须记录理由）、**可以/MAY**。 / Normative documents follow RFC 2119 style: **必须/MUST**, **不得/MUST NOT**, **应该/SHOULD** (deviation requires a recorded reason), **可以/MAY**.

### R10 文档格式 / Document Format
文档为纯 Markdown，不使用 YAML 元数据头。条款 ID 使用 `REQ-<AREA>-<NN>`、`ERR-<AREA>-<NN>`、`BENCH-<AREA>-<NN>`、`AC-<AREA>-<NN>`；中英文成对文件保持相同 ID。 / Documents are plain Markdown without YAML front matter. Clause IDs use `REQ-<AREA>-<NN>`, `ERR-<AREA>-<NN>`, `BENCH-<AREA>-<NN>`, and `AC-<AREA>-<NN>`; paired files keep identical IDs.

### R11 提交与分支 / Commits and Branches
- 提交信息使用 `<area>: <summary> / <中文摘要>` 或一句清晰的祈使句。 / Commit messages use `<area>: <summary> / <中文摘要>` or a clear imperative sentence.
- 版本遵循语义化版本，发布标签为 `v<版本>`（如 `v1.0.0`）；发布历史记录在 `CHANGELOG.md`。 / Versions follow semantic versioning with release tags `v<version>` (for example `v1.0.0`); release history is recorded in `CHANGELOG.md`.
- 不提交构建产物、密钥、本地笔记或个人路径；不重写已推送的历史。 / Never commit build artifacts, keys, local notes, or personal paths; never rewrite pushed history.

### R12 安全与权限 / Safety and Capability
编译器与工具链不得执行未经声明的 IO 或进程；能力声明、权限种类与沙箱边界记录在 `docs/specification/permissions/`。 / The compiler and toolchain must not perform undeclared IO or spawn processes; capability declarations, permission kinds, and sandbox boundaries are recorded in `docs/specification/permissions/`.

## 3. 仓库地图 / Repository Map

| 路径 Path | 内容 Contents |
|---|---|
| `README.md`, `README.zh-CN.md` | 项目入口与构建说明 / project entry and build instructions |
| `CONTRIBUTING.md`, `CONTRIBUTING.zh-CN.md` | 贡献流程与检查 / contribution workflow and checks |
| `SECURITY.md`, `SECURITY.zh-CN.md` | 漏洞报告与支持版本 / vulnerability reporting and supported versions |
| `CODE_OF_CONDUCT.md`, `CODE_OF_CONDUCT.zh-CN.md` | 行为准则 / code of conduct |
| `SUPPORT.md`, `SUPPORT.zh-CN.md` | 支持渠道 / support channels |
| `CHANGELOG.md` | 发布历史与破坏性变更 / release history and breaking changes |
| `ARCHITECTURE.md`, `ARCHITECTURE.zh-CN.md` | 架构摘要 / architecture summary |
| `docs/specification/` | 语言、标准库、链接器、诊断、权限、清单、目标、领域、双语规范 / language, stdlib, linker, diagnostics, permissions, manifest, targets, domains, bilingual specifications |
| `docs/architecture/` | 模块映射、编译管线、实现边界 / module map, pipeline, implementation boundary |
| `docs/development/` | 构建、测试、调试、CI、发布门禁 / build, test, debug, CI, release gates |
| `docs/benchmarks/` | 基准环境与测量方法 / benchmark environment and measurement methods |
| `docs/adr/` | 架构决策记录 / architecture decision records |
| `docs/glossary/` | 术语与条款 ID 约定 / terminology and clause-ID conventions |
| `src/`, `include/` | C11 编译器与工具链实现 / C11 compiler and toolchain implementation |
| `libs/` | 官方库包（`libs/<总分类>/<子分类>/<包名>/`） / official library packages |
| `tests/`, `benchmarks/` | 测试与基准 / tests and benchmarks |
| `scripts/` | 仓库脚本（文档检查、生成器；非产品运行路径） / repository scripts (doc checks, generators; not product runtime) |
| `targets/targets.json` | 目标描述表 / target descriptions |
| `.github/workflows/` | CI 与发布工作流 / CI and release workflows |

## 4. 文档写作要求 / Documentation Requirements

- 精确、可验收：每条规范可被测试、审计或评审。 / Precise and verifiable: every rule can be tested, audited, or reviewed.
- 不写空泛承诺；数字必须标注口径（机器、线程、缓存、样本）；无依据的阈值标 `TBD（缺少测量依据）`。 / No vague promises; every number states its basis (machine, threads, cache, sample); unsupported thresholds are marked `TBD（缺少测量依据）`.
- 中英术语首次出现时给出另一语言；术语以 `docs/glossary/` 为准；其他文档引用 `AGENTS.md` §4 时指本节。 / On first use give the other language for each term; `docs/glossary/` is authoritative.
- 规范变更同步更新受影响的矩阵、门禁、错误码、`CHANGELOG.md` 与必要时的 ADR。 / Specification changes update affected matrices, gates, error codes, `CHANGELOG.md`, and an ADR when needed.

## 5. 完成定义 / Definition of Done (every task)

1. 受影响的成对文档均已更新且内容对等。 / All affected document pairs are updated and equivalent.
2. 受影响的规范条目自洽（无悬空引用、无死链）。 / Affected specification clauses are self-consistent (no dangling references or dead links).
3. 如涉及可执行检查，给出实际执行的命令与结果；未运行的项标为未验证。 / Give commands actually run and their results when executable checks apply; mark unrun items as unverified.
4. `CHANGELOG.md` 记录了用户可见变更。 / `CHANGELOG.md` records user-visible changes.
5. 提交信息符合 R11。 / Commit message follows R11.
