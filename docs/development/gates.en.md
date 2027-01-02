# Quality and Release Gates

English | [简体中文](gates.zh-CN.md)

## 1. Purpose and Non-Goals

This specification defines li quality and release gates: version and tag rules, machine roles, hard prohibitions, acceptance requirements for each quality area, and gate failure handling and evidence retention. A release may be published only after all required gates for that version pass and evidence is retained.

### 1.1 Scope and Terminology

- This specification applies to quality judgment and delivery acceptance for every release. It uses RFC 2119 wording (**MUST**, **MUST NOT**, **SHOULD**, **MAY**).
- Terms: a gate (门禁) is an acceptance condition that MUST be met with retained evidence before release; evidence (证据) is a verifiable record such as commands, output summaries, dates, and machine configuration; unverified (未验证) is a check that has not actually run.

### 1.2 Gate Principles and Evidence

- All required gates for a release version **MUST** pass with retained evidence (commands, output summaries, dates, machine configuration). Items not run are marked "unverified" and **MUST NOT** be claimed as passing.
- Every release **MUST** append an entry to `CHANGELOG.md` recording gate evidence; affected paired Chinese/English documents **MUST** stay in sync.

### 1.3 Versions and Tags

- Versions follow semantic versioning (MAJOR.MINOR.PATCH); release tags are `v<version>` (for example `v1.0.10`). The current release is 1.0.10 with tag `v1.0.10`.
- Every release **MUST** increment the version according to SemVer: incompatible changes increment MAJOR, backward-compatible functionality increments MINOR, and backward-compatible fixes, documentation, CI, or tooling increment PATCH. Changes **MUST NOT** accumulate under `[Unreleased]` across releases without a version bump.
- A release tag **MUST** point to a commit that passes all gates; the version-to-tag mapping is authoritative in repository tags.

### 1.4 Machine Roles

Machine roles follow the gate specification §1.4:

| Role | Spec | Purpose |
|---|---|---|
| Local development / functional acceptance host (benchmark host) | 4 cores / 8GB | Daily development and functional acceptance; directly executes formal performance, compile-speed (1M-line cold compile, incremental compile), and compile-memory gates with the thresholds and recorded evidence in [benchmarks](../benchmarks/README.md) |
| GitHub Actions standard runner | 4 vCPU / 16GB | PR CI, differential/fuzz/diagnostic/crash tests, Tier sharding, and performance regression records |
| Minimum device line | 1 core / 512MB | Verifies no OOM and recoverable allocation failure |

### 1.5 Hard Prohibitions

- Prohibitions are hard gates: **MUST NOT** introduce a VM/bytecode virtual machine as runtime, sandbox, or acceptance environment; **MUST NOT** rely on a system C compiler, assembler, or linker to produce delivered artifacts; **MUST NOT** delete or relax existing gates to defer work ("fix it later").

- **REQ-GATE-02**: This document MUST NOT be read as granting permissions beyond §6; conflicts with other specifications follow the ownership division of [glossary](../glossary/README.md) §2.2.

## 2. Terminology References

### 2.1 Normative Language and Terms

Terminology follows the [glossary](../glossary/README.md); `MUST`, `MUST NOT`, `SHOULD`, and `MAY` are interpreted per §2.1 of that document; module-specific terms are glossed in the other language at first use.

### 2.2 Related Specifications

- Diagnostics and error codes: [`docs/specification/diagnostics/README.md`](../specification/diagnostics/README.md), [`docs/specification/diagnostics/codes.en.md`](../specification/diagnostics/codes.en.md)
- Manifests and lockfiles: [`docs/specification/manifest/README.md`](../specification/manifest/README.md)
- Permission model: [`docs/specification/permissions/README.md`](../specification/permissions/README.md)
- Object format and linker: [`docs/specification/linker/README.md`](../specification/linker/README.md)
- Target Tier matrix: [`docs/specification/targets/README.md`](../specification/targets/README.md)
- Full-domain coverage matrix: [`docs/specification/domains/README.md`](../specification/domains/README.md)
- Performance benchmark basis: [`docs/benchmarks/README.md`](../benchmarks/README.md)

## 3. Interface Contract


### 3.1 Specification Baseline and Documentation Quality (REQ-GATE-10)

All of the following MUST hold:

1. `docs/` contains: glossary, language overview, language specifications 01–11, bilingual specification, full-domain coverage matrix, Tier matrix, benchmark specification, diagnostics specification and error-code registry, manifest and lockfile specification, permission model, this gate document, and the specification index.
2. Chinese and English files are paired in the same directory: `README.md` with `README.zh-CN.md`, and other documents as `<name>.en.md` with `<name>.zh-CN.md`; `README.en.md` MUST NOT appear.
3. Paired files are clause-for-clause equivalent, with matching heading levels, clause IDs, table columns, and links; all internal Markdown links resolve.
4. Self-checks pass: every stable error code cited in the body appears in both `docs/specification/diagnostics/codes.en.md` and `codes.zh-CN.md` as a pair; the body contains no forbidden wording; no VM-isolation specification directory or VM mandate wording remains; no bytecode/VM entry promise appears.
5. Working rules and `CHANGELOG.md` are updated; the repository is committed and tagged.

### 3.2 Language Frontend and Semantics (REQ-GATE-11)

1. The self-built C11/C17 foundation library (arena allocator, buffers, string views, error handling) is available with unit tests.
2. The lexer covers all tokens of 01: Chinese/English keywords mapped to the same ID, identifiers, all literals, comments, lifetimes, and operators; lexical error codes match the registry.
3. The parser produces a unified AST covering core items/statements/expressions; mixed Chinese/English keywords produce identical ASTs.
4. The unified AST/IR entry exports a structurally stable intermediate representation; Chinese and English spellings of the same program yield equivalent ASTs.
5. Automated tests (unit + end-to-end) actually run and pass locally with commands and results recorded.

### 3.3 Types, Ownership, and Diagnostics (REQ-GATE-12)

1. Type checking covers 03 basic types, composite types, generics basics, and 04 ownership/borrow rules: moves, copies, borrows, lifetimes, mutability, and the `unsafe` boundary.
2. Optional memory modes (GC, RC, arena, manual) implement boundary checks and explicit conversion rules; error codes `LI-OWN-*`, `LI-BORROW-*`, and `LI-TYPE-*` match the registry.
3. Negative type/ownership suites and positive suites all pass; diagnostics carry stable error codes and locations.

### 3.4 IR and Internal Interpreter Boundary (REQ-GATE-13)

1. The self-built IR and development-time interpreter/bytecode serve only as internal semantic-smoke and test tools and do not enter the delivered runtime; there is no VM deliverable and no VM runtime.
2. All 20 top-level categories (`docs/specification/domains/`) have L0 semantic-smoke cases with fixed inputs and fixed expected outputs/error codes, and actually run and pass locally.
3. Syntax/type/ownership diagnostics hit expected error codes in negative cases; tests record commands, output summaries, and timestamps.

### 3.5 Native Backend, Object Format, and Linker (REQ-GATE-14)

1. Self-built backend, object file format, linker, startup code, and minimal runtime; directly produce x86_64 Linux native executables without invoking a system C toolchain on the generation path.
2. Programs use the self-built startup code and minimal runtime, execute basic programs, and exit with the entry return code; system calls are wrapped by the minimal runtime.
3. Local 4-core/8GB functional acceptance passes: unit, integration, and end-to-end tests actually run; machine configuration and results are recorded.
4. No VM may be introduced and no system linker may be relied upon; installation/generation steps are auditable.

### 3.6 Optimizer, Performance, and Compile Speed (REQ-GATE-15)

1. The optimizer (SSA, constant propagation, inlining, dead-code elimination, register allocation, etc., covering at least benchmark hot spots) is implemented and enabled in the default release profile.
2. Formal performance and compile-speed acceptance runs **directly on the benchmark host (4 cores / 8GB, exact configuration recorded)** without a VM.
3. Performance gate: runtime thresholds follow §4.1 of the [benchmark specification](../benchmarks/README.md) (geometric mean > 1.00× vs C `-O3` and Rust, no case < 0.95×). The formal gate applies to the ten-kernel benchmark suite v1 and remains unevaluated while none of those kernels is implemented; the four supplementary microbenchmarks meet the same numeric criteria in the 2027-01-02 record.
4. Compile-speed and compile-memory gate: the recorded thresholds are P95 ≤ 5.0 s and peak child RSS ≤ 512,000 KB for the 1M-line cold compile, and P95 < 100 ms for the 60,000-line incremental compile; commands, sampling rules, and the 2027-01-02 evidence are in the [benchmark specification](../benchmarks/README.md).
5. GitHub Actions records gaps without blocking PRs; formal gates accept only direct execution results on the benchmark host.

### 3.7 Target Matrix and Cross-Compilation (REQ-GATE-16)

1. All Tier 1 targets in the Tier matrix (`docs/specification/targets/`) have native backends and self-built object-format/linker support and can be cross-compiled on a single host (self-built toolchain, no external assembler/linker).
2. Tier 2 targets at least complete compile and minimal run verification (per the environment noted in the matrix); Tier 3 targets have their status recorded.
3. Target features and `@cfg` evaluation follow 11; platform differences have cross-target consistency tests.
4. The machine-readable target description list is frozen and included in tests.

### 3.8 C Standard Library/POSIX and FFI Boundary (REQ-GATE-17)

1. The C standard library compatibility interface and POSIX compatibility layer are implemented (per 08 FFI and the standard library specification) and pass a C conformance test subset and POSIX test cases.
2. FFI boundary safety contracts, ABI descriptions, and symbol mangling rules are implemented; `LI-FFI-*` diagnostics match the registry.
3. The cross-language C ABI conformance suite, unwinding boundary tests, and golden vectors actually run and pass.

### 3.9 Standard Library, Official Libraries, Toolchain, and Capability Sandbox (REQ-GATE-18)

1. Core standard library capabilities and L2 official library packages across the 20 top-level categories (at least one package per category with unit/integration tests, bilingual docs, and audit) are in place; the `libs/<category>/<subcategory>/<package>/li.toml + src/` layout is compliant.
2. The `li-lsp`, `li-dap`, `li-fmt`, `li-lint`, and `li-doc` tools are usable, with protocol conformance tests and regression suites passing.
3. The machine check for bilingual consistency (`li bilingual-check`) covers keyword tables, public API aliases, diagnostic catalog, CLI help, and doc comments; failure fails the gate.
4. Untrusted code (procedural macros, build extensions, scripts, plugins, fuzz targets) runs in a non-VM capability sandbox with explicitly granted permissions and audit records.
5. Local and CI runs record per-domain test results; domains missing dependencies are marked "unverified" and MUST NOT be claimed as passing.

### 3.10 Package Management, Signing, and Supply-Chain Audit (REQ-GATE-19)

1. Content-addressed package management, pluggable indexes, lockfiles, signature verification enabled by default, and offline builds; manifest and lockfile rules follow `docs/specification/manifest/`.
2. Package build, publish, audit, and dependency-resolution tests pass; cases where malicious packages or over-privileged hooks are rejected by the sandbox pass.
3. Bootstrap-style regression and fixed regression suites are stable; the documentation site is generated bilingually and link checks pass.

### 3.11 Release and Overall Delivery (REQ-GATE-20)

1. All 20 top-level categories reach L3 coverage (`docs/specification/domains/`): each category has at least one official package with bilingual docs, audit statistics, benchmark results, and cross-target records; L3 smoke tests all actually run and pass.
2. The benchmark host (4 cores/8GB, exact configuration recorded) directly runs the formal performance, 1M-line cold compile, peak memory, and incremental compile gates; cold-compile and incremental gates use the measured thresholds in §5.1–§5.2 of the benchmark specification, the formal runtime gate applies to the ten-kernel benchmark suite v1 and remains pending until those kernels exist, and the supplementary microbenchmarks meet the numeric criteria in the 2027-01-02 record.
3. The complete standard library, C standard library/POSIX compatibility layer, cross-Tier targets, toolchain, and package management pass their regressions; the minimum device line (1 core/512MB) verifies no OOM and recoverable allocation failure.
4. Security audit: `unsafe` statistics, FFI boundaries, permission sandbox escape tests, and supply-chain signature verification all pass; test evidence of no UB in safety zones is complete.
5. All affected specification documents are synchronized bilingually with valid links and no forbidden wording; the release tag `v<version>` is created for the release version.

### 3.12 Gate Failure Handling (REQ-GATE-21)

- Any failed required item means the gate fails; a version that fails its gates **MUST NOT** be released.
- When a hard-constraint conflict or infeasibility is found, record "finding + options + recommendation" in `CHANGELOG.md` with status "pending confirmation" under the change-control rule in the gate specification, and continue work that does not depend on the decision.
- Gate evidence is stored in `CHANGELOG.md` and repository test records; reports **MUST** distinguish "verified" from "unverified".

## 4. Process


1. Confirm the release version and tag per §1.3.
2. Run the commands required by §3 one by one and save outputs.
3. Fill evidence into the Appendix A template with hashes.
4. Any failed item fails the gate; handle it per §3.12.

- **REQ-GATE-40**: Implementations **MUST** follow this specification in the order above; a failed step MUST NOT produce an accepted build artifact.

## 5. Error Codes

- **ERR-GATE-01**: Error behaviors listed in this document **MUST** be reported with the stable error codes shown in §5 or registered in the [error-code registry](../specification/diagnostics/codes.en.md); unregistered error codes MUST NOT appear in release builds.

This document introduces no dedicated error codes. The codes referenced by §3 are all registered in the [error-code registry](../specification/diagnostics/codes.en.md), whose meanings are authoritative:


## 6. Permissions


- **REQ-GATE-60**: Clauses in this document MUST NOT be read as granting file, network, process, or environment access; permission granting, declaration, and enforcement follow the [permission model](../specification/permissions/README.md).

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Basis | Fallback condition |
|---|---|---|---|---|---|
| Error-code references | Every code cited in the body is registered | Run `python3 scripts/check_docs.py` | All error codes | Exact counts | Any unregistered code fails the gate |
| Performance thresholds | This document sets no numeric performance threshold | Given by `BENCH-*` clauses in the [benchmark specification](../benchmarks/README.md) | Per benchmark specification | Per benchmark specification | Unmeasured items MUST NOT be claimed as passing |

Benchmark-type gates use measured results from the [benchmark specification](../benchmarks/README.md); cold compile and incremental compile meet their recorded thresholds, the supplementary microbenchmarks meet the §4.1 numeric criteria, and the formal runtime gate for benchmark suite v1 remains unevaluated because none of its ten kernels is implemented (benchmark §4.2 and §7).


## 8. Compatibility and Versions

- This document is fixed at specification version 1.0.0 (status `frozen`); semantic changes can only be introduced by a new edition, with at least one edition of deprecation warning.
- Error codes and error behaviors remain stable; adding or changing an error code **MUST** update the [error-code registry](../specification/diagnostics/codes.en.md) and keep both languages paired.
- **REQ-GATE-80**: Version changes **MUST** record evidence per this specification; targets not declared in the target matrix MUST NOT be claimed as supported.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-GATE-02 | Explicit test item | Each gate item's command is executable on a 4-core/8GB host and produces evidence; unrun checks are not claimed as passing | All cases pass with no unexpected failures |
| AC-GATE-03 | Automated script | Check that every error code in the body is registered | 0 unregistered error codes |

### 9.1 Appendix A: Gate Evidence Record Template (Non-Normative)

The field layout below is only a format reference and adds no gate requirement:

```text
Version and tag: <X.Y.Z / vX.Y.Z>
Date and time: <UTC or with timezone>
Machine configuration: <role, CPU, memory, storage, OS, toolchain versions>
Repository state: <commit hash, tag>
Checks:
  - <command>
    Result: <pass/fail/unverified; pass/fail counts; elapsed>
    Output summary: <key output>
Evidence location: <CHANGELOG.md entry, CI run link, or repository record>
```

