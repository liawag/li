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
- GitHub Actions 4 vCPU/16GB and other hosts are regression records only and may record gaps to the target, but are not formal gate evidence (the machine roles in the gate specification, §1.4).
- Runtime benchmarks use at least 30 warm samples and report median (or per-benchmark notes), geometric mean, and per-case ratios; ratio = `reference time / li time`, >1.00 means li is faster. Samples include warmup and outlier-removal rules; raw data is retained.
- Given the same source, dependencies, target description, features, and options, benchmark artifacts are byte-for-byte reproducible; performance data is never embedded in artifacts.

| Machine role | Specification | Use in benchmark acceptance |
|---|---|---|
| Benchmark host (local dev/functional acceptance) | 4 cores / 8GB | Directly executes formal performance, compile-speed, and compile-memory gates, plus regression records and functional acceptance |
| GitHub Actions standard runner | 4 vCPU / 16GB | PR CI, shards, and performance regression records only |
| Minimum device line | 1 core / 512MB | Verifies no OOM, graceful degradation, and recoverable allocation failure (§6.1) |

### 3.2 Runtime Performance Gate (BENCH-PERF-11)

#### §4.1 Formal Gate Criteria

- **Formal gate**: li release build (`release` profile, optimizer enabled) compared with C `-O3` and Rust `--release` on the 4-core/8GB benchmark host, using the median (P50) of at least 30 samples per kernel; li **MUST** achieve a geometric-mean ratio > 1.00× against each reference (ratio = reference P50 / li P50) and **MUST NOT** have any single case below 0.95×.
- **Recorded basis (2027-01-02, x86_64, 4-CPU affinity / ~8.2 GiB)**: the supplementary microbenchmark set (`int_loop_sum`, `fib_rec`, `arith_mix`, `branch_heavy`) meets these numeric criteria with geometric mean 1.134355× vs C `-O3` and 1.419829× vs Rust; minimum single-case ratios are 1.087875× (C) and 1.269987× (Rust). This set is not part of benchmark suite v1. The formal suite gate is **not evaluated** because none of the ten suite v1 kernels is implemented (§4.2). Raw data and commands: [measurement record](../../benchmarks/results/2027-01-02-x86_64/README.md).

#### §4.2 Benchmark Suite v1

Benchmark suite v1 (only grows thereafter; replacements require recorded rationale and before/after comparisons) consists of the ten kernels below. None has a li implementation yet, so their three-language comparison and thresholds stay `TBD (缺少测量依据)` until the blocking language features exist. Separately, four supplementary microbenchmarks (`int_loop_sum`, `fib_rec`, `arith_mix`, `branch_heavy`) have semantic-equivalent li, C, and Rust implementations in `benchmarks/li/`, `benchmarks/c/`, and `benchmarks/rust/`; they were measured in the 2027-01-02 record as a pre-screening comparison, are not part of suite v1, and do not substitute for the suite gate:

| Benchmark | Workload | Notes | Status |
|---|---|---|---|
| `nbody` | floating-point numerical simulation | — | Not implemented: requires f64 execution and arrays |
| `fannkuch` | integer permutations and array access | — | Not implemented: requires arrays and indexing |
| `spectral-norm` | floating-point loops and math functions | — | Not implemented: requires f64 execution and math functions |
| `binary-trees` | allocation/reclamation and recursion | C/Rust use malloc/free/Box; li measures the default ownership path and optionally arena mode; the main gate uses the default ownership path | Not implemented: requires structs, heap allocation, and ownership references |
| `mandelbrot` | mixed bitwise and floating-point | — | Not implemented: requires f64 execution and bitwise ops |
| `regex-reduce` | string/regex or hand-written reduction | no external libraries | Not implemented: requires string type and string operations |
| `hashmap` | hash-table insert/lookup/delete | — | Not implemented: requires structs, arrays, heap allocation, and string keys |
| `json-parse` | medium-scale JSON parsing | no external libraries; each language uses its standard library/official implementation; li uses the `std` data module | Not implemented: requires string/struct/heap support and the li `std` data module |
| `sort` | integer sorting | no language built-in sort; hand-written quicksort/mergesort | Not implemented: requires arrays |
| `http-roundtrip` | local loopback HTTP request/response | measuring protocol parsing and allocation | Not implemented: requires strings, structs, and a network/socket layer |

#### §4.3 Reference Implementations and Comparison

- Each benchmark provides semantically equivalent C, Rust, and li implementations; C is recorded with both `-O3 -march=native` and `-O3`; the main gate compares against Rust `--release` and C `-O3` (without `-march=native`). Standard-library differences must be disclosed in the report.
- For the four supplementary microbenchmarks, C `-O3 -march=native` P50 ranged from 0.545× to 0.989× of C `-O3`. Wall-clock time includes process startup and standard-library/runtime startup (li links a static self-built runtime; C and Rust link their standard runtimes), and these four kernels run in 0.3–1.3 ms, so startup is a visible share of the measured time. Per-kernel values are in the [measurement record](../../benchmarks/results/2027-01-02-x86_64/README.md).

#### §4.4 Parallel/Multithreaded Benchmarks

- Parallel/multithreaded benchmarks are listed separately, not mixed into the single-thread geometric mean; thread count and scaling efficiency must be reported.

### 3.3 Compile-Speed Gate (BENCH-PERF-12)

#### §5.1 Cold Compile

- **Cold compile**: with clean caches (build and query caches cleared), compile 1 million lines of li source (a generated, semantically valid standard test project; exact topology frozen in the benchmark manifest); from process start to artifact write completion (frontend, type checking, IR, optimization, codegen, and self-built linking), `li build --no-cache` **MUST** have P95 wall time ≤ 5.0 s over at least 5 samples and peak child RSS ≤ 512,000 KB (0.5GB). `li check` time and peak memory are recorded as diagnostic metrics. Thresholds are grounded in the 2027-01-02 measurement: build P50 1.834 s, P95 1.901 s, P99 1.914 s, peak RSS 472,180 KB; check P50 0.875 s, P95 1.036 s, peak RSS 417,860 KB ([measurement record](../../benchmarks/results/2027-01-02-x86_64/README.md)). Generator and runner: `benchmarks/gen_cold_compile.py`, `benchmarks/cold_compile_bench.py`.

#### §5.2 Incremental Compile

- **Incremental compile**: after priming (cold build, image-hit rebuild, and one unmeasured modification that populates function-level cache entries), perform at least 20 measured modifications each changing one constant in one function body and rebuilding to the same output path in a fresh process; P95 wall time through artifact write **MUST** be < 100 ms with per-sample cache reuse recorded (`benchmarks/incremental_compile_bench.py`). The threshold is grounded in the 2027-01-02 measurement on a 60,000-line/7,501-function project (cold build 0.097 s): P50 86.91 ms, P95 88.90 ms, P99 90.04 ms; every measured sample reused 7,499/7,501 functions; the unmeasured warm-up took 108.47 ms with 0/7,501 reused ([measurement record](../../benchmarks/results/2027-01-02-x86_64/README.md)).

#### §5.3 Execution Environment and Gate Consequences

- Cold and incremental compiles run directly on the benchmark host (4 cores / 8GB); thread count, parallel strategy, cache state, filesystem, and measurement tools are recorded with results. The thresholds in §5.1 and §5.2 are grounded in the recorded 2027-01-02 measurement; re-measure when hardware or compiler flags change. Failing a defined target fails the gate; no "fix it later" exemption exists.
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
| Runtime performance | Any ratio below the §4.1 criteria on the supplementary microbenchmarks; formal suite gate not evaluated until all ten suite v1 kernels are implemented | §4.1 |
| Benchmark fairness | Standard-library differences undisclosed, semantically equivalent three-language implementations missing, or parallel benchmarks mixed into the single-thread geometric mean | §4.3, §4.4 |
| Cold compile | P95 > 5.0 s or peak RSS > 512,000 KB; failure also when build and query caches are not cleared | §5.1 |
| Incremental compile | P95 ≥ 100 ms, fewer than 20 measured modifications, or cache reuse not recorded | §5.2 |
| Safety and checks | Disabling bounds/overflow/divide-by-zero checks for benchmark scores, or replacing the main gate with `unsafe` benchmarks | §6.2 |
| Minimum device line | OOM on 1 core / 512MB, or crash/undefined behavior under allocation-failure injection | §6.1 |
| Archival and reporting | Raw data not retained, machine and commands not recorded, or unrun items claimed as passed | §3, §5.3, §6.3 |

- Benchmark suite change rules are given in §4.2: v1 only grows thereafter, and replacements require recorded rationale and before/after comparisons.
- This specification is fixed at version 1.0.0; hard constraints and numerical targets must not be changed unilaterally, and infeasibility or conflicts are recorded in `CHANGELOG.md` as pending confirmation under the change-control rule in the gate specification.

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
| Runtime performance (suite v1) | P50 ratios per §4.1: geometric mean >1.00× vs C `-O3` and Rust; every case ≥0.95× | `benchmarks/run_benchmarks.sh` on the ten suite v1 kernels | 30 per kernel | P50; reference/li | Any missed target fails the gate; unevaluated while no suite v1 kernel is implemented |
| Supplementary microbenchmarks (4) | P50 ratios per §4.1: geometric mean >1.00× vs C `-O3` and Rust; every case ≥0.95× | `benchmarks/run_benchmarks.sh` | 30 per kernel | P50; reference/li | Any missed target fails this pre-screening check; does not replace the suite v1 gate |
| Cold compile (1M lines) | P95 ≤ 5.0 s; peak RSS ≤ 512,000 KB | `benchmarks/cold_compile_bench.py --samples 5 --lines 1000000` | 5 | wall time; child `ru_maxrss` | Any missed target fails the gate |
| Incremental compile (60k lines) | P95 < 100 ms | `benchmarks/incremental_compile_bench.py --samples 20 --lines 60000` | 20 | wall time; cache reuse | Any missed target fails the gate |

Recorded basis (2027-01-02, 4-CPU-affinity / ~8.2 GiB x86_64 host): the four supplementary microbenchmarks meet the §4.1 numeric criteria; the cold-compile and incremental-compile gates meet their thresholds; the formal runtime gate for suite v1 remains unevaluated because none of the ten kernels listed in §4.2 is implemented. Evidence: [measurement record](../../benchmarks/results/2027-01-02-x86_64/README.md).


## 8. Compatibility and Versions

- This document is fixed at specification version 1.0.0 (status `frozen`); semantic changes are introduced only by a new edition, with a deprecation warning at least one edition in advance.
- Error codes and error behavior are stable before 1.0.0; adding or changing a code **MUST** update the [error-code registry](../specification/diagnostics/codes.en.md) and stay paired across languages.
- **BENCH-PERF-80**: Version changes **MUST** record evidence per the [gate specification](../development/gates.en.md); a target not declared in the target matrix **MUST NOT** be claimed as supported.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-PERF-02 | Explicit test item | On the 4-core/8GB benchmark host run `benchmarks/run_benchmarks.sh` (30 samples), `cold_compile_bench.py` (5 samples, 1M lines), and `incremental_compile_bench.py` (20 samples, 60k lines); the supplementary microbenchmarks pass, while none of the ten suite v1 kernels is implemented | Cold and incremental gates pass; supplementary microbenchmark check passes; formal suite v1 runtime gate pending |
| AC-PERF-03 | Automated script | Check every error code cited in the body is registered | 0 unregistered codes |

