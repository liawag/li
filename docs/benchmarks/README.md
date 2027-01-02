# Performance, Compile-Speed, and Memory Benchmarks (Baseline v1)

English | [简体中文](README.zh-CN.md)

## 1. Purpose and Non-Goals


> Abstract: This specification defines the formal acceptance basis for li runtime performance, compile speed, memory, and the minimum device line (最低设备线), including benchmark host (基准机, 4 cores / 8GB) requirements, the formal runtime performance gate, cold compile (冷编译) and incremental compile (增量编译) gates, memory and safety constraints, and result archival and failure conditions.

- This specification covers the machine basis, statistical method, hard numerical targets, memory and minimum-device-line verification, and result archival requirements for formal runtime performance and compile-speed acceptance.
- This specification applies to compiler and optimizer engineers, performance and benchmark maintainers, CI and release owners, and acceptance and gate maintainers.
- Non-goals: This specification does not prescribe optimizer algorithms, concrete benchmark program sources, or CI workflow implementations; benchmark program sources, commands, and raw data are archived under `benchmarks/` per §6.3; the normative constraints of the runtime performance gate and compile-speed gate are given in §4 and §5.

- **BENCH-PERF-02**: This document **MUST NOT** be read as granting permissions beyond §6; where documents conflict, ownership is decided per §2.2 of the [glossary](../glossary/README.md).

## 2. Terminology

### 2.1 Normative Language and Terms

- This document uses RFC 2119 wording: **MUST** (必须) is an absolute requirement, **MUST NOT** (不得) an absolute prohibition, **SHOULD** (应该) a recommendation that may be deviated from only with a recorded reason, and **MAY** (可以) an option. 
- Terminology follows the [Glossary](../glossary/README.md), including benchmark host (基准机, 4 cores / 8GB), cold compile (冷编译), incremental compile (增量编译), geometric mean (几何平均), formal gate (正式门禁), and minimum device line (最低设备线).
- Reading guide: performance engineers focus on §3–§4; compiler implementers focus on §5–§6; release and gate maintainers focus on §3, §6.3, and §7.

### 2.2 Related Specifications

| Specification | Relationship to this specification |
|---|---|
| [Glossary](../glossary/README.md) | Authoritative definitions of benchmark host, cold compile, incremental compile, geometric mean, and minimum device line. |
| [Quality and Release Gates](../development/gates.en.md) | Performance, compile-speed, and memory gate requirements. |
| [Platform and architecture tier matrix](../specification/targets/README.md) | Formal gate machine basis and cross-Tier consistency requirements. |
| [Full-domain coverage matrix](../specification/domains/README.md) | L3 benchmark result requirements and domain verification scope. |
| [06 Error handling, panic, and allocation failure](../specification/language/06-errors.en.md) | Allocation-failure injection, recoverable error, and diagnostic abort rules. |

## 3. Interface Contract


### 3.1 Measurement Basis and Machine Roles (BENCH-PERF-10)

- Formal performance and compile-speed acceptance **MUST** run **directly** on the **benchmark host (4 cores / 8GB RAM)**, with no VM and no container resource limits; results record the exact CPU model, core count, memory, storage, kernel, compiler version, thread count, compiler flags, sample count, peak compile memory, and raw data path.
- GitHub Actions 4 vCPU/16GB and other hosts are regression records only and may record gaps to the target, but are not formal gate evidence (`AGENTS.md` R6).
- Runtime benchmarks use at least 30 warm samples and report median (or per-benchmark notes), geometric mean, and per-case ratios; ratio = `reference time / li time`, >1.00 means li is faster. Samples include warmup and outlier-removal rules; raw data is retained.
- Given the same source, dependencies, target description, features, and options, benchmark artifacts are byte-for-byte reproducible; performance data is never embedded in artifacts.

| Machine role | Specification | Use in benchmark acceptance |
|---|---|---|
| Benchmark host (local dev/functional acceptance) | 4 cores / 8GB | Directly executes formal performance, compile-speed, and compile-memory gates, plus regression records and functional acceptance |
| GitHub Actions standard runner | 4 vCPU / 16GB | PR CI, shards, and performance regression records only |
| Minimum device line | 1 core / 512MB | Verifies no OOM, graceful degradation, and recoverable allocation failure (§6.1) |

### 3.2 Runtime Performance Gate (BENCH-PERF-11)

#### §4.1 Formal Gate Criteria

- **Formal gate**: the runtime performance threshold is **TBD (缺少测量依据)**: the complete 10-benchmark set and the Rust baseline are not implemented under `benchmarks/`; once available, compare geometric-mean runtime and per-case ratios against C `-O3` and Rust `--release` on the 4-core/8GB benchmark host.

#### §4.2 Benchmark Suite v1

Benchmark suite v1 (only grows thereafter; replacements require recorded rationale and before/after comparisons). Only `fib_rec`, `int_loop_sum`, `branch_heavy`, and `arith_mix` are implemented in `benchmarks/li/` and `benchmarks/c/`; the other six benchmarks and the Rust baseline are TBD (missing implementations):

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

#### §4.3 Reference Implementations and Comparison

- Each benchmark provides semantically equivalent C, Rust, and li implementations; C is recorded with both `-O3 -march=native` and `-O3`; the main gate compares against Rust `--release` and C `-O3` (without `-march=native`). Standard-library differences must be disclosed in the report.

#### §4.4 Parallel/Multithreaded Benchmarks

- Parallel/multithreaded benchmarks are listed separately, not mixed into the single-thread geometric mean; thread count and scaling efficiency must be reported.

### 3.3 Compile-Speed Gate (BENCH-PERF-12)

#### §5.1 Cold Compile

- **Cold compile**: with clean caches (build and query caches cleared), compile 1 million lines of li source (a generated, semantically valid standard test project; single executable target or multiple package targets; exact topology frozen in the benchmark manifest), from process start to artifact write completion (frontend, type checking, IR, optimization, codegen, and self-built linking) threshold and peak compile memory (RSS) threshold are **TBD (缺少测量依据)**: the 1M-line benchmark generator and runner exist (`benchmarks/gen_cold_compile.py`, `benchmarks/cold_compile_bench.py`), but a complete 1M-line run on the 4-core/8GB benchmark host has not been recorded.

#### §5.2 Incremental Compile

- **Incremental compile**: after modifying a constant or a few expressions in one function body, recompiling through artifact write takes threshold **TBD (缺少测量依据)**; at least 20 modifications are measured at the 95th percentile with cache hit state recorded (`benchmarks/incremental_compile_bench.py`).

#### §5.3 Execution Environment and Gate Consequences

- Cold and incremental compiles run directly on the benchmark host (4 cores / 8GB); thread count, parallel strategy, cache state, filesystem, and measurement tools are recorded with results. The numerical thresholds are TBD (缺少测量依据) until a complete benchmark run is recorded; failing a defined target fails the gate; no "fix it later" exemption exists.
- Additional diagnostic metrics (not standalone hard gates): 1M-line `li check` time, frontend/backend peak memory, cache hit rate, and per-phase time breakdown.

### 3.4 Memory, Minimum Device Line, and Capability Constraints (BENCH-PERF-13)

#### §6.1 Memory and Minimum Device Line

- Minimum device line (1 core / 512MB): the compiler and runtime must not OOM when compiling and running small projects; under injected allocation failures they follow the rules of [06 Error Handling, Panic, and Allocation Failure](../specification/language/06-errors.en.md) (recoverable error or diagnostic abort), never crash or exhibit undefined behavior.
- Runtime peak memory is recorded separately; allocator failure-injection tests are part of release acceptance.
- Benchmark programs should avoid unreasonable memory use; peak RSS is reported.

#### §6.2 Safety and Language Constraints

- Safe code must have no undefined behavior (UB, 未定义行为); bounds, overflow, and divide-by-zero checks are included in li's measured performance, and must not be disabled to win benchmark scores (`unsafe` benchmarks may be listed separately but do not replace the main gate).
- The development-time interpreter/bytecode serves semantic smoke tests only and never participates in performance benchmarks.

#### §6.3 Archival and Reporting

- Benchmark results, commands, machine configuration, and raw data must be archived under `benchmarks/` and summarized in `benchmarks/results/` and `CHANGELOG.md`; unrun items are marked "unverified".

### 3.5 Failure Modes and Change Control (BENCH-PERF-14)

| Scenario | Failure condition | Normative basis |
|---|---|---|
| Formal gate machine | Running outside the benchmark host (4 cores / 8GB), or using a VM/container resource limits, or treating CI results as formal gate evidence | §3 |
| Runtime performance | Threshold TBD (缺少测量依据): full benchmark set and Rust baseline not yet measured | §4.1 |
| Benchmark fairness | Standard-library differences undisclosed, semantically equivalent three-language implementations missing, or parallel benchmarks mixed into the single-thread geometric mean | §4.3, §4.4 |
| Cold compile | Thresholds TBD (缺少测量依据); failure also when build and query caches are not cleared | §5.1 |
| Incremental compile | Threshold TBD (缺少测量依据); failure when fewer than 20 modifications or cache hit state not recorded | §5.2 |
| Safety and checks | Disabling bounds/overflow/divide-by-zero checks for benchmark scores, or replacing the main gate with `unsafe` benchmarks | §6.2 |
| Minimum device line | OOM on 1 core / 512MB, or crash/undefined behavior under allocation-failure injection | §6.1 |
| Archival and reporting | Raw data not retained, machine and commands not recorded, or unrun items claimed as passed | §3, §5.3, §6.3 |

- Benchmark suite change rules are given in §4.2: v1 only grows thereafter, and replacements require recorded rationale and before/after comparisons.
- This specification is fixed at version 1.0.0; hard constraints and numerical targets must not be changed unilaterally, and infeasibility or conflicts are recorded in `CHANGELOG.md` as pending confirmation per `AGENTS.md` R8.

## 4. Process


1. Compile the benchmark set at a fixed build profile on the 4-core/8GB benchmark host.
2. Repeat runs per the timing rules in §3 and record raw samples and medians.
3. Compare against reference-implementation baselines and decide pass or fail per the §4 thresholds.
4. Archive raw data, machine information, and script versions.

- **BENCH-PERF-40**: An implementation **MUST** apply this specification in the order above; failure at any step **MUST NOT** produce a build artifact that is subject to acceptance.

## 5. Error Codes

- **ERR-PERF-01**: The error behavior listed here **MUST** be reported with the stable error code shown in §5 or registered in the [error-code registry](../specification/diagnostics/codes.en.md); unregistered codes **MUST NOT** appear in published builds.

This document introduces no error codes of its own. The codes cited in §3 are all registered in the [error-code registry](../specification/diagnostics/codes.en.md); the registry is authoritative for their meaning:


## 6. Permissions


- **BENCH-PERF-60**: No clause of this document **MUST** be read as granting file, network, process, or environment access; grant, declaration, and enforcement of permissions follow the [permission model](../specification/permissions/README.md).

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Counting rule | Fallback |
|---|---|---|---|---|---|
| Error-code citations | Every cited code is registered | Run `python3 scripts/check_docs.py` | All error codes | Exact counts | Any unregistered code fails the gate |

The complete 10 benchmarks and Rust reference baseline in §4.2 are not run yet (TBD: the 10 benchmark implementations and Rust baseline data are missing; blockers and unblock conditions are in §4.2 and §7). Thresholds MUST NOT be reported as passing before then.


## 8. Compatibility and Versions

- This document is fixed at specification version 1.0.0 (status `frozen`); semantic changes are introduced only by a new edition, with a deprecation warning at least one edition in advance.
- Error codes and error behavior are stable before 1.0.0; adding or changing a code **MUST** update the [error-code registry](../specification/diagnostics/codes.en.md) and stay paired across languages.
- **BENCH-PERF-80**: Version changes **MUST** record evidence per the [gate specification](../development/gates.en.md); a target not declared in the target matrix **MUST NOT** be claimed as supported.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-PERF-02 | Explicit test item | The benchmark script repeats runs on the 4-core/8GB host and reports medians with sample counts; the 10 benchmarks and Rust baseline in §4.2 are not fully run yet | All cases pass with no unexpected failure |
| AC-PERF-03 | Automated script | Check every error code cited in the body is registered | 0 unregistered codes |

