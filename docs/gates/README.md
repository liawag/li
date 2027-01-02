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

English | [简体中文](README.zh-CN.md)

## 1. Purpose and Non-Goals

This specification defines the li milestone order from M0 to M10, version mapping, machine roles, hard prohibitions, and the exit gates for each milestone, together with failure handling and evidence-retention requirements. The next milestone may start only after every required gate of the current milestone has passed with retained evidence.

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
| Local dev / functional acceptance (M5/M10 benchmark host) | 4 cores / 8GB | Functional development and acceptance for M0–M10, plus formal M5 and M10 acceptance of performance, compile speed (1M-line cold compile ≤5s, incremental <100ms), and compile memory (peak RSS ≤0.5GB) |
| GitHub Actions standard runner | 4 vCPU / 16GB | PR CI, differential/fuzz/diagnostic/crash tests, Tier shards, and perf regression records |
| Minimum device line | 1 core / 512MB | Verifies no OOM and recoverable allocation failure |

### 1.5 Hard Prohibitions

- Prohibitions are hard gates: no VM/bytecode virtual machine may serve as runtime, sandbox, or acceptance environment; no reliance on a system C compiler/assembler/linker to generate deliverables; existing gates **MUST NOT** be deleted or relaxed under a promise to "fix it later".

- **REQ-GATE-01**: The normative requirements of this document are the items carrying `REQ-`, `ERR-`, or `BENCH-` identifiers in §3–§8; examples and "Note (non-normative)" blocks add no requirements.
- **REQ-GATE-02**: This document **MUST NOT** be read as granting permissions beyond §6; where documents conflict, ownership is decided per §2.2 of the [glossary](../glossary/README.md).

## 2. Terminology

### 2.1 Normative Language and Terms

Terminology follows the [glossary](../glossary/README.md); `MUST`, `MUST NOT`, `SHOULD`, and `MAY` are interpreted per §2.1 of that document, and module-specific terms are glossed in the other language at first use.

### 2.2 Related Specifications

- Diagnostics and error codes: [`docs/diagnostics/README.md`](../diagnostics/README.md), [`docs/diagnostics/codes.en.md.md`](../diagnostics/codes.en.md)
- Manifest and lockfile: [`docs/manifest/README.md`](../manifest/README.md)
- Permission model: [`docs/permissions/README.md`](../permissions/README.md)
- Object file format and linker (M4): [`docs/linker/README.md`](../linker/README.md)
- Target Tier matrix: [`docs/targets/README.md`](../targets/README.md)
- Full-domain coverage matrix: [`docs/domains/README.md`](../domains/README.md)
- Performance benchmark basis: [`docs/benchmarks/README.md`](../benchmarks/README.md)

## 3. Interface Contract

This chapter is the interface contract. Each subsection is one numbered clause `REQ-GATE-NN`; identifiers correspond one-to-one with the Chinese version. The tables, code blocks, and rule lists inside a subsection belong to that clause.

### 3.1 M0 Specification Freeze (0.1.0) (REQ-GATE-10, formerly §2)

All must hold:

1. `docs/{zh-CN,en}/` contains: glossary, language overview, language specifications 01–11, bilingual specification, full-domain coverage matrix, Tier matrix, benchmark baseline v1, diagnostics specification and error-code registry, manifest and lockfile specifications, permission model, and this gate document.
2. `docs/{zh-CN,en}/` contains the documentation index and M0 milestone record; root entry `README.md` and `README.zh-CN.md` link to each other.
3. Relative paths correspond one-to-one between the Chinese and English trees, with clause-for-clause equivalent semantics; all internal Markdown links resolve.
4. Self-checks pass: every stable error code cited in the documents appears in `docs/{zh-CN,en}/diagnostics/codes.md`; no forbidden marketing label appears in the body; no VM-isolation spec directory or VM-mandate wording remains; no bytecode/VM entry promise remains.
5. Working rules and `笔记.md` are updated; the repository is committed and tagged `v0.1.0`.
6. No executable artifacts are required for this milestone; if code already exists, its build and test results **MUST** be recorded as evidence and must not be presented as acceptance of capabilities beyond the M0 specifications.

### 3.2 M1 Basic Compiler Frontend (0.2.0) (REQ-GATE-11, formerly §3)

1. Self-built C11/C17 foundation library (arena allocator, buffer, string view, error handling) is usable with unit tests.
2. The lexer covers all tokens in 01: Chinese/English keywords mapped to one ID, identifiers, all literals, comments, lifetimes, operators; lexical error codes match the registry.
3. The parser builds a unified AST covering core items/statements/expressions; mixed Chinese/English keywords produce the same AST.
4. The unified AST/IR entry can export a structurally stable intermediate representation; Chinese and English spellings of one program yield equivalent ASTs.
5. Automated tests (unit + end-to-end) actually run and pass on the local machine, with commands and results recorded.

### 3.3 M2 Type System and Ownership (0.3.0) (REQ-GATE-12, formerly §4)

1. Type checking covers 03 basic types, composite types, basic generics, and 04 ownership/borrowing: moves, copies, borrows, lifetimes, mutability, `unsafe` boundaries.
2. Boundary checks and explicit conversion rules for optional memory modes (GC, RC, arena, manual) are implemented; error codes `LI-OWN-*`, `LI-BORROW-*`, `LI-TYPE-*` match the registry.
3. Negative type/ownership suites and positive suites all pass; diagnostics carry stable error codes and locations.

### 3.4 M3 Self-Built IR and Full-Domain Semantic Smoke (0.4.0) (REQ-GATE-13, formerly §5)

1. The self-built IR and development-time interpreter/bytecode serve only as internal semantic smoke and testing tools; they never enter the delivered runtime. No VM deliverables or VM runtime exist.
2. Each of the 20 top-level categories (`docs/domains/`) has L0 semantic smoke cases with fixed inputs and expected outputs/error codes, actually run and passed locally.
3. Syntax/type/ownership diagnostics hit expected error codes in negative cases; commands, output summaries, and timestamps are recorded.

### 3.5 M4 First Native Backend x86_64 (0.5.0) (REQ-GATE-14, formerly §6)

1. Self-built backend, object format, linker, startup code, and minimal runtime; directly emit x86_64 Linux native executables, with no system C toolchain invoked in the generation path.
2. Programs use the self-built startup code and minimal runtime, execute basic programs, and exit with the entry return code; syscalls are wrapped by the minimal runtime.
3. Local 4-core/8GB functional acceptance passes: unit, integration, and end-to-end tests actually run; machine configuration and results recorded.
4. No VM and no dependency on a system linker; installation/generation steps are auditable.

### 3.6 M5 Optimizer and Performance Target (0.6.0) (REQ-GATE-15, formerly §7)

1. The optimizer (SSA/constant propagation/inlining/dead-code elimination/register allocation, covering at least benchmark hotspots) is implemented and enabled in the default release profile.
2. Formal performance and compile-speed acceptance runs **directly** on the **M5 benchmark host (4 cores / 8GB, exact configuration recorded)**, with no VM.
3. Performance gate: geometric-mean runtime beats both C `-O3` and Rust `--release` (>1.00×), with no single case below 0.95×; programs, compiler flags, sample counts, and statistics follow `docs/benchmarks/`.
4. Compile-speed and compile-memory gate: 1M-line cold compile **≤5 seconds** and peak compile memory (RSS) **≤0.5GB**; incremental compile <100ms (M5 benchmark host, repeated samples and cache state recorded); exceeding 5 seconds or 0.5GB is a **severe failure** (gate failure).
5. GitHub Actions records the gap without blocking PRs; formal gates accept only direct execution results from the M5 benchmark host.

### 3.7 M6 Multi-Architecture and Cross-Compilation (0.7.0) (REQ-GATE-16, formerly §8)

1. All Tier 1 targets (`docs/targets/`) have native backends and self-built object format/linker support, cross-compiled from one host with the self-built toolchain and no external assembler/linker.
2. Tier 2 targets at least complete compile and minimal execution verification (per the environment noted in the matrix); Tier 3 targets record status.
3. Target features and `@cfg` evaluation are implemented per 11, with cross-target consistency tests for platform differences.
4. The machine-readable target description list is frozen and included in tests.

### 3.8 M7 Complete C Standard Library and POSIX Compatibility Layer (0.8.0, B3 separate) (REQ-GATE-17, formerly §9)

1. Complete C standard library compatibility interfaces and the POSIX compatibility layer are implemented (per 08 FFI and the standard library specification), passing a C conformance subset and POSIX test suite.
2. FFI boundary safety contracts, ABI descriptions, and symbol mangling rules are implemented; `LI-FFI-*` diagnostics match the registry.
3. Cross-language C ABI conformance suite, unwind-boundary tests, and golden vectors actually run and pass.

### 3.9 M8 Standard Library, FFI, Full-Domain Official Libraries, Toolchain (0.9.0) (REQ-GATE-18, formerly §10)

1. Core standard library capabilities and L2 official library packages for all 20 top-level categories (at least one tested, bilingual-documented, audited package each) exist; `libs/<category>/<subcategory>/<package>/li.toml + src/` layout holds.
2. `li-lsp`, `li-dap`, `li-fmt`, `li-lint`, `li-doc` are usable; protocol conformance tests and regression suites pass.
3. The bilingual consistency machine check (`li bilingual-check`) covers keyword tables, public API aliases, diagnostic catalogs, CLI help, and doc comments; failure fails the gate.
4. Untrusted code (procedural macros, build extensions, scripts, plugins, fuzz targets) runs in non-VM capability sandboxes with explicitly granted permissions and audit records.
5. Local and CI record each domain's results; domains missing dependencies are marked "unverified" and never claimed as passed.

### 3.10 M9 Package Management and Ecosystem (0.10.0) (REQ-GATE-19, formerly §11)

1. Content-addressed package management, pluggable indexes, lockfiles, signature verification on by default, and offline builds; manifest and lockfile rules follow `docs/manifest/`.
2. Package build, publish, audit, and dependency resolution tests pass; cases where malicious packages/over-privileged hooks are rejected by the sandbox pass.
3. Self-hosting-style toolchain regressions and fixed regression suites are stable; bilingual documentation sites generate and pass link checks.

### 3.11 M10 Overall Acceptance (1.0.0) (REQ-GATE-20, formerly §12)

1. All 20 top-level categories reach L3 coverage (`docs/domains/`): at least one official package per category with bilingual docs, audit statistics, benchmarks, and cross-target records; L3 smoke cases all actually run and pass.
2. The 4-core/8GB benchmark host (concrete configuration recorded) directly executes formal performance, 1M-line cold compile ≤5s (peak memory ≤0.5GB), and incremental <100ms gates; all pass.
3. Complete standard library + C stdlib/POSIX compatibility layer, cross-Tier targets, toolchain, and package management pass their regressions; minimum device line (1 core/512MB) verifies no OOM and recoverable allocation failure.
4. Security audit: `unsafe` statistics, FFI boundaries, permission sandbox escape tests, and supply-chain signature verification all pass; evidence that safe code has no UB is complete.
5. All affected bilingual specs are synchronized, links resolve, no forbidden wording; tag `v1.0.0`.

### 3.12 Handling Gate Failures (REQ-GATE-21, formerly §13)

- Any required item failing means the M is incomplete; the next M **MUST NOT** be entered.
- On finding a hard-constraint conflict or infeasibility, record "finding + options + recommendation" in `笔记.md` per `AGENTS.md` R8, mark it "pending confirmation", and continue work that does not depend on the decision.
- Gate evidence is kept in `docs/{zh-CN,en}/m<N>.md` and `笔记.md`; reports **MUST** distinguish "verified" from "unverified".

## 4. Process

This chapter describes the process for applying this specification and adds no semantic rules.

1. Determine the milestone and version from the mapping in §1.3.
2. Run each required command for the milestone and save its output.
3. Fill the evidence template in Appendix A and attach hashes.
4. Any failed item fails the gate and is handled per §13.

- **REQ-GATE-40**: An implementation **MUST** apply this specification in the order above; failure at any step **MUST NOT** produce a build artifact that is subject to acceptance.

## 5. Error Codes

- **ERR-GATE-01**: The error behavior listed here **MUST** be reported with the stable error code shown in §5 or registered in the [error-code registry](../diagnostics/codes.en.md); unregistered codes **MUST NOT** appear in published builds.

This document introduces no error codes of its own. The codes cited in §3 are all registered in the [error-code registry](../diagnostics/codes.en.md); the registry is authoritative for their meaning:

(none)

## 6. Permissions

This module defines no runtime capabilities and adds no permission kinds.

- **REQ-GATE-60**: No clause of this document **MUST** be read as granting file, network, process, or environment access; grant, declaration, and enforcement of permissions follow the [permission model](../permissions/README.md).

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Counting rule | Fallback |
|---|---|---|---|---|---|
| Paired clauses and headings | Clause ID sets equal across languages; heading depth sequences identical | Run the check script in §9 | All documents | Exact counts; any miss fails | Any mismatch fails the gate |
| Error-code citations | Every cited code is registered | Run the check script in §9 | All error codes | Exact counts | Any unregistered code fails the gate |
| Performance thresholds | None in this document | Given by `BENCH-*` clauses of the [benchmark specification](../benchmarks/README.md) | Per benchmark spec | Per benchmark spec | Unmeasured claims MUST NOT be reported as passing |

Benchmark gates depend on measured results from the benchmark specification; its §4.2 ten benchmarks are not fully run, so the related performance gates are recorded as TBD (blockers in §7 of that document).

- **BENCH-GATE-01**: This document has 17 clauses and 12 contract subsections; the counts **MUST** be equal in both languages. Measured by the §9 script over all documents; fallback is failure on unequal counts.

## 8. Compatibility and Versions

- This document is frozen at M0 (`spec_version: 0.1.0`, status `frozen`); semantic changes are introduced only by a new edition, with a deprecation warning at least one edition in advance.
- Error codes and error behavior are stable before 1.0.0; adding or changing a code **MUST** update the [error-code registry](../diagnostics/codes.en.md) and stay paired across languages.
- **REQ-GATE-80**: Version changes **MUST** record evidence per the [gate specification](../gates/README.md); a target not declared in the target matrix **MUST NOT** be claimed as supported.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-GATE-01 | Automated script | Run the §9 script to compare clause IDs, acceptance-case IDs, and heading depth sequences across languages | Prints `ok=True` |
| AC-GATE-02 | Explicit test item | Commands for each milestone entry run on the 4-core/8GB host and produce evidence; checks not run are never claimed as passing | All cases pass with no unexpected failure |
| AC-GATE-03 | Automated script | Check every error code cited in the body is registered | 0 unregistered codes |

### 9.1 Appendix A: Gate Evidence Record Template (Non-Normative)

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

### 9.2 Acceptance check script

```sh
python3 - <<'PY'
import re, sys
en = open('docs/gates/README.md', encoding='utf-8').read()
zh = open('docs/gates/README.zh-CN.md', encoding='utf-8').read()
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
rc = 'REQ-GATE'
ac = 'AC-GATE'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 17
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
