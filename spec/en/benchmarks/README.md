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

## 1. Basis and Machine

- Formal performance and compile-speed acceptance **MUST** run **directly** on the **high-spec benchmark host** (≥16 cores / 32GB RAM / NVMe storage), with no VM and no container resource limits; results record the exact CPU model, core count, memory, storage, kernel, compiler version, thread count, compiler flags, sample count, and raw data path.
- Local 4-core/8GB and GitHub Actions 4 vCPU/16GB results are regression records only and may record gaps to the target, but are not formal gate evidence (`AGENTS.md` R6).
- Runtime benchmarks use at least 30 warm samples and report median (or per-benchmark notes), geometric mean, and per-case ratios; ratio = `reference time / li time`, >1.00 means li is faster. Samples include warmup and outlier-removal rules; raw data is retained.
- Given the same source, dependencies, target description, features, and options, benchmark artifacts are byte-for-byte reproducible; performance data is never embedded in artifacts.

## 2. Runtime Performance Gate

- **Formal gate (M5, M10)**: li release profile (optimizer enabled) **MUST** beat both **C `-O3`** and **Rust `--release`** in geometric-mean runtime (>1.00× vs each), and **no single case may fall below 0.95×**.
- Benchmark suite v1 (only grows thereafter; replacements require recorded rationale and before/after comparisons):
  - `nbody`: floating-point simulation;
  - `fannkuch`: integer permutations and array access;
  - `spectral-norm`: floating-point loops and math functions;
  - `binary-trees`: allocation/reclamation and recursion (C/Rust use malloc/free/Box; li measures the default ownership path and optionally arena mode; the main gate uses the default ownership path);
  - `mandelbrot`: mixed bitwise and floating-point;
  - `regex-reduce`: string/regex or hand-written reduction (no external libraries);
  - `hashmap`: hash-table insert/lookup/delete;
  - `json-parse`: medium-scale JSON parsing (no external libraries; each language uses its standard library/official implementation; li uses the `std` data module);
  - `sort`: integer sorting (no language built-in sort; hand-written quicksort/mergesort);
  - `http-roundtrip`: local loopback HTTP request/response (measuring protocol parsing and allocation).
- Each benchmark provides semantically equivalent C, Rust, and li implementations; C is recorded with both `-O3 -march=native` and `-O3`; the main gate compares against Rust `--release` and C `-O3` (without `-march=native`). Standard-library differences must be disclosed in the report.
- Parallel/multithreaded benchmarks are listed separately, not mixed into the single-thread geometric mean; thread count and scaling efficiency must be reported.

## 3. Compile-Speed Gate

- **Cold compile**: with clean caches (build and query caches cleared), compile 1 million lines of li source (a generated, semantically valid standard test project; single executable target or multiple package targets; exact topology frozen in the benchmark manifest), from process start to artifact write completion (frontend, type checking, IR, optimization, codegen, and self-built linking) **≤ 1 second**.
- **Incremental compile**: after modifying a constant or a few expressions in one function body, recompiling through artifact write takes **< 100 milliseconds**; at least 20 modifications measured at the 95th percentile, with cache hit state recorded.
- Cold and incremental compiles run directly on the high-spec host; thread count, parallel strategy, cache state, filesystem, and measurement tools are recorded with results. Failing a hard target fails the M5/M10 gate; no "fix it later" exemption exists.
- Additional diagnostic metrics (not standalone hard gates): 1M-line `li check` time, frontend/backend peak memory, cache hit rate, and per-phase time breakdown.

## 4. Memory and Minimum Device

- Minimum device line (1 core / 512MB): the compiler and runtime must not OOM when compiling and running small projects; under injected allocation failures they follow 06 rules (recoverable error or diagnostic abort), never crash or exhibit undefined behavior.
- Runtime peak memory is recorded separately; allocator failure-injection tests belong to M10 acceptance.
- Benchmark programs should avoid unreasonable memory use; peak RSS is reported.

## 5. Gates Related to Performance-Sensitive Capabilities

- Safe code must have no UB; bounds, overflow, and divide-by-zero checks are included in li's measured performance, and must not be disabled to win benchmark scores (`unsafe` benchmarks may be listed separately but do not replace the main gate).
- The M3 development-time interpreter/bytecode serves semantic smoke tests only and never participates in performance benchmarks.
- Benchmark results, commands, machine configuration, and raw data must be archived under `benchmarks/` and summarized in `docs/{zh-CN,en}/m<N>.md` and `笔记.md`; unrun items are marked "unverified".
