---
title: Performance, Compile-Speed, and Memory Benchmarks (Baseline v1)
document_id: LI-SPEC-BENCH-001
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# Performance, Compile-Speed, and Memory Benchmarks (Baseline v1)

[简体中文](../../zh-CN/benchmarks/README.md) | English

> Non-normative abstract: This specification defines the formal acceptance basis for li runtime performance, compile speed, memory, and the minimum device line (最低设备线), including high-spec benchmark host (高配基准机) requirements, the M5/M10 runtime performance gate, cold compile (冷编译) and incremental compile (增量编译) gates, memory and safety constraints, and result archival and failure conditions.

## 1. Scope and Non-Goals

- This specification covers the machine basis, statistical method, hard numerical targets, memory and minimum-device-line verification, and result archival requirements for formal runtime performance and compile-speed acceptance.
- This specification applies to compiler and optimizer engineers, performance and benchmark maintainers, CI and release owners, and acceptance and gate maintainers.
- Non-goals (non-normative): This specification does not prescribe optimizer algorithms, concrete benchmark program sources, or CI workflow implementations; benchmark program sources, commands, and raw data are archived under `benchmarks/` per §6.3; the normative constraints of the runtime performance gate and compile-speed gate are given in §4 and §5.

## 2. Normative Language, Terminology, and Reading Guide

- This document uses RFC 2119 wording: **MUST** (必须) is an absolute requirement, **MUST NOT** (不得) an absolute prohibition, **SHOULD** (应该) a recommendation that may be deviated from only with a recorded reason, and **MAY** (可以) an option. Explanations, rationale, and verification notes marked "non-normative" add no requirements.
- Terminology follows the [Glossary](../glossary/README.md), including high-spec benchmark host (高配基准机), cold compile (冷编译), incremental compile (增量编译), geometric mean (几何平均), formal gate (正式门禁), and minimum device line (最低设备线).
- Reading guide (non-normative): performance engineers focus on §3–§4; compiler implementers focus on §5–§6; release and gate maintainers focus on §3, §6.3, and §7.

## 3. Measurement Basis and Machine Roles

- Formal performance and compile-speed acceptance **MUST** run **directly** on the **M5 benchmark host (4 cores / 8GB RAM)**, with no VM and no container resource limits; results record the exact CPU model, core count, memory, storage, kernel, compiler version, thread count, compiler flags, sample count, peak compile memory, and raw data path.
- GitHub Actions 4 vCPU/16GB and other hosts are regression records only and may record gaps to the target, but are not formal gate evidence (`AGENTS.md` R6).
- Runtime benchmarks use at least 30 warm samples and report median (or per-benchmark notes), geometric mean, and per-case ratios; ratio = `reference time / li time`, >1.00 means li is faster. Samples include warmup and outlier-removal rules; raw data is retained.
- Given the same source, dependencies, target description, features, and options, benchmark artifacts are byte-for-byte reproducible; performance data is never embedded in artifacts.

| Machine role | Specification | Use in benchmark acceptance |
|---|---|---|
| M5 benchmark host (local dev/functional acceptance) | 4 cores / 8GB | Directly executes formal M5 performance, compile-speed, and compile-memory gates, plus regression records and functional acceptance |
| High-spec benchmark host | ≥16 cores / 32GB / NVMe | Directly executes M10 final acceptance and incremental-compile gates |
| GitHub Actions standard runner | 4 vCPU / 16GB | PR CI, shards, and performance regression records only |
| Minimum device line | 1 core / 512MB | Verifies no OOM, graceful degradation, and recoverable allocation failure (§6.1) |

## 4. Runtime Performance Gate

### 4.1 Formal Gate Criteria

- **Formal gate (M5, M10)**: li release profile (`release`, optimizer enabled) **MUST** beat both **C `-O3`** and **Rust `--release`** in geometric-mean runtime (>1.00× vs each), and **no single case may fall below 0.95×**.

### 4.2 Benchmark Suite v1

Benchmark suite v1 (only grows thereafter; replacements require recorded rationale and before/after comparisons):

| Benchmark | Workload | Notes |
|---|---|---|
| `nbody` | floating-point numerical simulation | — |
| `fannkuch` | integer permutations and array access | — |
| `spectral-norm` | floating-point loops and math functions | — |
| `binary-trees` | allocation/reclamation and recursion | C/Rust use malloc/free/Box; li measures the default ownership path and optionally arena mode; the main gate uses the default ownership path |
| `mandelbrot` | mixed bitwise and floating-point | — |
| `regex-reduce` | string/regex or hand-written reduction | no external libraries |
| `hashmap` | hash-table insert/lookup/delete | — |
| `json-parse` | medium-scale JSON parsing | no external libraries; each language uses its standard library/official implementation; li uses the `std` data module |
| `sort` | integer sorting | no language built-in sort; hand-written quicksort/mergesort |
| `http-roundtrip` | local loopback HTTP request/response | measuring protocol parsing and allocation |

### 4.3 Reference Implementations and Comparison

- Each benchmark provides semantically equivalent C, Rust, and li implementations; C is recorded with both `-O3 -march=native` and `-O3`; the main gate compares against Rust `--release` and C `-O3` (without `-march=native`). Standard-library differences must be disclosed in the report.

### 4.4 Parallel/Multithreaded Benchmarks

- Parallel/multithreaded benchmarks are listed separately, not mixed into the single-thread geometric mean; thread count and scaling efficiency must be reported.

## 5. Compile-Speed Gate

### 5.1 Cold Compile

- **Cold compile**: with clean caches (build and query caches cleared), compile 1 million lines of li source (a generated, semantically valid standard test project; single executable target or multiple package targets; exact topology frozen in the benchmark manifest), from process start to artifact write completion (frontend, type checking, IR, optimization, codegen, and self-built linking) **≤ 10 seconds**, and peak compile memory (RSS) **≤ 0.5GB**; exceeding either is a severe failure (gate failure).

### 5.2 Incremental Compile

- **Incremental compile**: after modifying a constant or a few expressions in one function body, recompiling through artifact write takes **< 100 milliseconds**; at least 20 modifications measured at the 95th percentile, with cache hit state recorded.

### 5.3 Execution Environment and Gate Consequences

- Cold and incremental compiles run directly on the M5 benchmark host (4 cores / 8GB); thread count, parallel strategy, cache state, filesystem, and measurement tools are recorded with results. Compile time over 10 seconds or peak compile memory over 0.5GB is a severe failure; failing a hard target fails the M5/M10 gate; no "fix it later" exemption exists.
- Additional diagnostic metrics (not standalone hard gates): 1M-line `li check` time, frontend/backend peak memory, cache hit rate, and per-phase time breakdown.

## 6. Memory, Minimum Device Line, and Capability Constraints

### 6.1 Memory and Minimum Device Line

- Minimum device line (1 core / 512MB): the compiler and runtime must not OOM when compiling and running small projects; under injected allocation failures they follow the rules of [06 Error Handling, Panic, and Allocation Failure](../language/06-errors.md) (recoverable error or diagnostic abort), never crash or exhibit undefined behavior.
- Runtime peak memory is recorded separately; allocator failure-injection tests belong to M10 acceptance.
- Benchmark programs should avoid unreasonable memory use; peak RSS is reported.

### 6.2 Safety and Language Constraints

- Safe code must have no undefined behavior (UB, 未定义行为); bounds, overflow, and divide-by-zero checks are included in li's measured performance, and must not be disabled to win benchmark scores (`unsafe` benchmarks may be listed separately but do not replace the main gate).
- The M3 development-time interpreter/bytecode serves semantic smoke tests only and never participates in performance benchmarks.

### 6.3 Archival and Reporting

- Benchmark results, commands, machine configuration, and raw data must be archived under `benchmarks/` and summarized in `docs/{zh-CN,en}/m<N>.md` and `笔记.md`; unrun items are marked "unverified".

## 7. Failure Modes and Change Control

> The following is an index summary of normative clauses (non-normative) and adds no requirements; the corresponding clauses in the body govern.

| Scenario | Failure condition | Normative basis |
|---|---|---|
| Formal gate machine | Running outside the M5 benchmark host (4 cores / 8GB), or using a VM/container resource limits, or treating CI results as formal gate evidence | §3 |
| Runtime performance | Geometric mean not better than both C `-O3` and Rust `--release` (>1.00×), or any single case below 0.95× | §4.1 |
| Benchmark fairness | Standard-library differences undisclosed, semantically equivalent three-language implementations missing, or parallel benchmarks mixed into the single-thread geometric mean | §4.3, §4.4 |
| Cold compile | 1M-line cold compile over 10 seconds, peak compile memory over 0.5GB (severe failure), or build and query caches not cleared | §5.1 |
| Incremental compile | 100 milliseconds or more, or fewer than 20 modifications, or cache hit state not recorded | §5.2 |
| Safety and checks | Disabling bounds/overflow/divide-by-zero checks for benchmark scores, or replacing the main gate with `unsafe` benchmarks | §6.2 |
| Minimum device line | OOM on 1 core / 512MB, or crash/undefined behavior under allocation-failure injection | §6.1 |
| Archival and reporting | Raw data not retained, machine and commands not recorded, or unrun items claimed as passed | §3, §5.3, §6.3 |

- Benchmark suite change rules are given in §4.2: v1 only grows thereafter, and replacements require recorded rationale and before/after comparisons.
- This specification is frozen at M0 as 0.1.0; hard constraints and numerical targets must not be changed unilaterally, and infeasibility or conflicts are recorded in `笔记.md` as pending confirmation per `AGENTS.md` R8.

## 8. Related Specifications

| Specification | Relationship to this specification |
|---|---|
| [Glossary](../glossary/README.md) | Authoritative definitions of high-spec benchmark host, cold compile, incremental compile, geometric mean, and minimum device line. |
| [Acceptance gates](../gates/README.md) | Milestone attribution of M5 and M10 performance, compile-speed, and memory gates. |
| [Platform and architecture tier matrix](../targets/README.md) | Formal gate machine basis and cross-Tier consistency requirements. |
| [Full-domain coverage matrix](../domains/README.md) | L3 benchmark result requirements and domain verification scope. |
| [06 Error handling, panic, and allocation failure](../language/06-errors.md) | Allocation-failure injection, recoverable error, and diagnostic abort rules. |
