---
title: M0–M10 Acceptance Gates
document_id: LI-SPEC-GATES-001
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# M0–M10 Acceptance Gates

## Abstract

This specification defines the li milestone order from M0 to M10, version mapping, machine roles, hard prohibitions, and the exit gates for each milestone, together with failure handling and evidence-retention requirements. The next milestone may start only after every required gate of the current milestone has passed with retained evidence.

## 1. General

### 1.1 Scope and Terminology

- This specification applies to acceptance and delivery decisions for all milestones M0–M10. It uses RFC 2119 terms (**MUST**, **MUST NOT**, **SHOULD**, **MAY**); paragraphs marked "non-normative" (非规范说明) add no requirements.
- Terminology: milestone (里程碑) is a sequentially delivered stage; gate (门禁) is an acceptance condition that must be satisfied with retained evidence before a milestone completes; evidence (证据) is verifiable records such as commands, output summaries, dates, and machine configuration; unverified (未验证) marks a check that was not actually run.

### 1.2 Milestone Order and Evidence

- Milestones advance strictly in order M0 → M1 → … → M10; before entering the next M, every required gate of the current M **MUST** pass with evidence retained (command, output summary, date, machine configuration). Items not run are marked "unverified" and **MUST NOT** be claimed as passed.
- Each M **MUST** end with an update to `笔记.md` (append only) recording gate evidence; affected paired Chinese/English documents **MUST** be updated together.

### 1.3 Version Mapping

The version mapping is fixed as follows:

| Milestone | Version | Tag |
|---|---|---|
| M0 | 0.1.0 | `v0.1.0` |
| M1 | 0.2.0 | `v0.2.0` |
| M2 | 0.3.0 | `v0.3.0` |
| M3 | 0.4.0 | `v0.4.0` |
| M4 | 0.5.0 | `v0.5.0` |
| M5 | 0.6.0 | `v0.6.0` |
| M6 | 0.7.0 | `v0.7.0` |
| M7 | 0.8.0 | `v0.8.0` |
| M8 | 0.9.0 | `v0.9.0` |
| M9 | 0.10.0 | `v0.10.0` |
| M10 | 1.0.0 | `v1.0.0` |

Each completed M **MUST** be tagged with a semantic version `v<version>` (`v0.1.0`…`v0.10.0`, `v1.0.0`).

### 1.4 Machine Roles

Machine roles follow `AGENTS.md` R6:

| Role | Specification | Use |
|---|---|---|
| Local dev / functional acceptance (M5 benchmark host) | 4 cores / 8GB | Functional development and acceptance for M0–M5, plus formal M5 acceptance of performance, compile speed (1M-line cold compile ≤10s, incremental <100ms), and compile memory (peak RSS ≤0.5GB) |
| GitHub Actions standard runner | 4 vCPU / 16GB | PR CI, differential/fuzz/diagnostic/crash tests, Tier shards, and perf regression records |
| High-spec benchmark host | ≥16 cores / 32GB / NVMe | M10 final acceptance (no longer required for M5) |
| Minimum device line | 1 core / 512MB | Verifies no OOM and recoverable allocation failure |

### 1.5 Hard Prohibitions

- Prohibitions are hard gates: no VM/bytecode virtual machine may serve as runtime, sandbox, or acceptance environment; no reliance on a system C compiler/assembler/linker to generate deliverables; existing gates **MUST NOT** be deleted or relaxed under a promise to "fix it later".

## 2. M0 Specification Freeze (0.1.0)

All must hold:

1. `spec/{zh-CN,en}/` contains: glossary, language overview, language specifications 01–11, bilingual specification, full-domain coverage matrix, Tier matrix, benchmark baseline v1, diagnostics specification and error-code registry, manifest and lockfile specifications, permission model, and this gate document.
2. `docs/{zh-CN,en}/` contains the documentation index and M0 milestone record; root entry `README.md` and `README.zh-CN.md` link to each other.
3. Relative paths correspond one-to-one between the Chinese and English trees, with clause-for-clause equivalent semantics; all internal Markdown links resolve.
4. Self-checks pass: every stable error code cited in the documents appears in `spec/{zh-CN,en}/diagnostics/codes.md`; no forbidden marketing label appears in the body; no VM-isolation spec directory or VM-mandate wording remains; no bytecode/VM entry promise remains.
5. Working rules and `笔记.md` are updated; the repository is committed and tagged `v0.1.0`.
6. No executable artifacts are required for this milestone; if code already exists, its build and test results **MUST** be recorded as evidence and must not be presented as acceptance of capabilities beyond the M0 specifications.

## 3. M1 Basic Compiler Frontend (0.2.0)

1. Self-built C11/C17 foundation library (arena allocator, buffer, string view, error handling) is usable with unit tests.
2. The lexer covers all tokens in 01: Chinese/English keywords mapped to one ID, identifiers, all literals, comments, lifetimes, operators; lexical error codes match the registry.
3. The parser builds a unified AST covering core items/statements/expressions; mixed Chinese/English keywords produce the same AST.
4. The unified AST/IR entry can export a structurally stable intermediate representation; Chinese and English spellings of one program yield equivalent ASTs.
5. Automated tests (unit + end-to-end) actually run and pass on the local machine, with commands and results recorded.

## 4. M2 Type System and Ownership (0.3.0)

1. Type checking covers 03 basic types, composite types, basic generics, and 04 ownership/borrowing: moves, copies, borrows, lifetimes, mutability, `unsafe` boundaries.
2. Boundary checks and explicit conversion rules for optional memory modes (GC, RC, arena, manual) are implemented; error codes `LI-OWN-*`, `LI-BORROW-*`, `LI-TYPE-*` match the registry.
3. Negative type/ownership suites and positive suites all pass; diagnostics carry stable error codes and locations.

## 5. M3 Self-Built IR and Full-Domain Semantic Smoke (0.4.0)

1. The self-built IR and development-time interpreter/bytecode serve only as internal semantic smoke and testing tools; they never enter the delivered runtime. No VM deliverables or VM runtime exist.
2. Each of the 20 top-level categories (`spec/domains/`) has L0 semantic smoke cases with fixed inputs and expected outputs/error codes, actually run and passed locally.
3. Syntax/type/ownership diagnostics hit expected error codes in negative cases; commands, output summaries, and timestamps are recorded.

## 6. M4 First Native Backend x86_64 (0.5.0)

1. Self-built backend, object format, linker, startup code, and minimal runtime; directly emit x86_64 Linux native executables, with no system C toolchain invoked in the generation path.
2. Programs use the self-built startup code and minimal runtime, execute basic programs, and exit with the entry return code; syscalls are wrapped by the minimal runtime.
3. Local 4-core/8GB functional acceptance passes: unit, integration, and end-to-end tests actually run; machine configuration and results recorded.
4. No VM and no dependency on a system linker; installation/generation steps are auditable.

## 7. M5 Optimizer and Performance Target (0.6.0)

1. The optimizer (SSA/constant propagation/inlining/dead-code elimination/register allocation, covering at least benchmark hotspots) is implemented and enabled in the default release profile.
2. Formal performance and compile-speed acceptance runs **directly** on the **M5 benchmark host (4 cores / 8GB, exact configuration recorded)**, with no VM.
3. Performance gate: geometric-mean runtime beats both C `-O3` and Rust `--release` (>1.00×), with no single case below 0.95×; programs, compiler flags, sample counts, and statistics follow `spec/benchmarks/`.
4. Compile-speed and compile-memory gate: 1M-line cold compile **≤10 seconds** and peak compile memory (RSS) **≤0.5GB**; incremental compile <100ms (M5 benchmark host, repeated samples and cache state recorded); exceeding 10 seconds or 0.5GB is a **severe failure** (gate failure).
5. GitHub Actions records the gap without blocking PRs; formal gates accept only direct execution results from the M5 benchmark host.

## 8. M6 Multi-Architecture and Cross-Compilation (0.7.0)

1. All Tier 1 targets (`spec/targets/`) have native backends and self-built object format/linker support, cross-compiled from one host with the self-built toolchain and no external assembler/linker.
2. Tier 2 targets at least complete compile and minimal execution verification (per the environment noted in the matrix); Tier 3 targets record status.
3. Target features and `@cfg` evaluation are implemented per 11, with cross-target consistency tests for platform differences.
4. The machine-readable target description list is frozen and included in tests.

## 9. M7 Complete C Standard Library and POSIX Compatibility Layer (0.8.0, B3 separate)

1. Complete C standard library compatibility interfaces and the POSIX compatibility layer are implemented (per 08 FFI and the standard library specification), passing a C conformance subset and POSIX test suite.
2. FFI boundary safety contracts, ABI descriptions, and symbol mangling rules are implemented; `LI-FFI-*` diagnostics match the registry.
3. Cross-language C ABI conformance suite, unwind-boundary tests, and golden vectors actually run and pass.

## 10. M8 Standard Library, FFI, Full-Domain Official Libraries, Toolchain (0.9.0)

1. Core standard library capabilities and L2 official library packages for all 20 top-level categories (at least one tested, bilingual-documented, audited package each) exist; `libs/<category>/<subcategory>/<package>/li.toml + src/` layout holds.
2. `li-lsp`, `li-dap`, `li-fmt`, `li-lint`, `li-doc` are usable; protocol conformance tests and regression suites pass.
3. The bilingual consistency machine check (`li bilingual-check`) covers keyword tables, public API aliases, diagnostic catalogs, CLI help, and doc comments; failure fails the gate.
4. Untrusted code (procedural macros, build extensions, scripts, plugins, fuzz targets) runs in non-VM capability sandboxes with explicitly granted permissions and audit records.
5. Local and CI record each domain's results; domains missing dependencies are marked "unverified" and never claimed as passed.

## 11. M9 Package Management and Ecosystem (0.10.0)

1. Content-addressed package management, pluggable indexes, lockfiles, signature verification on by default, and offline builds; manifest and lockfile rules follow `spec/manifest/`.
2. Package build, publish, audit, and dependency resolution tests pass; cases where malicious packages/over-privileged hooks are rejected by the sandbox pass.
3. Self-hosting-style toolchain regressions and fixed regression suites are stable; bilingual documentation sites generate and pass link checks.

## 12. M10 Final Acceptance (1.0.0)

1. All 20 top-level categories reach L3 coverage (`spec/domains/`): at least one official package per category with bilingual docs, audit statistics, benchmarks, and cross-target records; L3 smoke cases all actually run and pass.
2. The high-spec host directly executes performance, 1M-line cold compile ≤10s (peak memory ≤0.5GB), and incremental <100ms formal gates; all pass.
3. Complete standard library + C stdlib/POSIX compatibility layer, cross-Tier targets, toolchain, and package management pass their regressions; minimum device line (1 core/512MB) verifies no OOM and recoverable allocation failure.
4. Security audit: `unsafe` statistics, FFI boundaries, permission sandbox escape tests, and supply-chain signature verification all pass; evidence that safe code has no UB is complete.
5. All affected bilingual specs are synchronized, links resolve, no forbidden wording; tag `v1.0.0`.

## 13. Handling Gate Failures

- Any required item failing means the M is incomplete; the next M **MUST NOT** be entered.
- On finding a hard-constraint conflict or infeasibility, record "finding + options + recommendation" in `笔记.md` per `AGENTS.md` R8, mark it "pending confirmation", and continue work that does not depend on the decision.
- Gate evidence is kept in `docs/{zh-CN,en}/m<N>.md` and `笔记.md`; reports **MUST** distinguish "verified" from "unverified".

## Appendix A: Gate Evidence Record Template (Non-Normative)

The field layout below is only a reference for recording; it adds no gate requirements:

```text
Milestone: M<N> (version <X.Y.Z>)
Date and time: <UTC or with timezone>
Machine configuration: <role, CPU, memory, storage, OS, toolchain versions>
Repository state: <commit hash, tag>
Checks:
  - <command>
    Result: <passed/failed/unverified; pass/fail counts; duration>
    Output summary: <key output>
Evidence location: <docs/{zh-CN,en}/m<N>.md, 笔记.md entry>
```

## Appendix B: Related Specifications (Non-Normative)

- Diagnostics and error codes: [`spec/diagnostics/README.md`](../diagnostics/README.md), [`spec/diagnostics/codes.md`](../diagnostics/codes.md)
- Manifest and lockfile: [`spec/manifest/README.md`](../manifest/README.md)
- Permission model: [`spec/permissions/README.md`](../permissions/README.md)
- Object file format and linker (M4): [`spec/linker/README.md`](../linker/README.md)
- Target Tier matrix: [`spec/targets/README.md`](../targets/README.md)
- Full-domain coverage matrix: [`spec/domains/README.md`](../domains/README.md)
- Performance benchmark basis: [`spec/benchmarks/README.md`](../benchmarks/README.md)
