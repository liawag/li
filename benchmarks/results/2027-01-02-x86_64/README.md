# Benchmark Measurement Record: 2027-01-02 (x86_64)

English | [简体中文](README.zh-CN.md)

## 1. Environment

| Item | Value |
|---|---|
| Host | Linux x86_64, kernel `6.6.69-cube.guest.3.3.1.2-gb0027f4cd117` |
| CPU | AMD EPYC 9K65 192-Core Processor; host exposes 5 logical CPUs, process affinity restricted to CPUs `0-3` with `taskset -c 0-3` |
| Memory | 8,627,816 kB total (`~8.2 GiB`) |
| Storage | overlay filesystem, 3% used at measurement time |
| li | `li 1.0.0` (`build/li`, Clang release build) |
| C | gcc/cc 13.3.0, `-std=c11 -O3` (main comparison); `-std=c11 -O3 -march=native` (recorded separately) |
| Rust | rustc 1.99.1, `-C opt-level=3 -C debug-assertions=off -C overflow-checks=off --edition 2021` |
| Python | 3.11.1 (timing driver) |
| Parallelism | serial single-process sampling; no parallel benchmarks |

## 2. Commands

```sh
taskset -c 0-3 env SAMPLES=30 WARMUPS=5 LI_BIN=$PWD/build/li \
  BENCH_BUILD_DIR=$PWD/benchmarks/build \
  BENCH_RESULTS_DIR=$PWD/benchmarks/results/2027-01-02-x86_64/runtime \
  sh benchmarks/run_benchmarks.sh

taskset -c 0-3 python3 benchmarks/cold_compile_bench.py \
  --samples 5 --lines 1000000 --li-bin build/li \
  --json-out benchmarks/results/2027-01-02-x86_64/cold-compile.json

taskset -c 0-3 python3 benchmarks/incremental_compile_bench.py \
  --samples 20 --lines 60000 --li-bin build/li \
  --json-out benchmarks/results/2027-01-02-x86_64/incremental-compile.json
```

Raw files: `runtime/` (`metadata.txt`, `results.tsv`, `comparison.tsv`, `summary.txt`, `raw/*.tsv`), `cold-compile.{txt,json}`, `incremental-compile.{txt,json}`, `runtime-console.txt`.

## 3. Supplementary Runtime Microbenchmarks (4 Kernels)

These four kernels form a supplementary microbenchmark set and are **not** part of the ten-kernel benchmark suite v1. All four have semantically equivalent li, C, and Rust implementations under `benchmarks/li/`, `benchmarks/c/`, and `benchmarks/rust/`. Values are P50 wall-clock seconds from 30 timed samples after 5 warmups; ratios are reference P50 / li P50 (>1.00 means li faster). Raw samples include process startup.

| Kernel | li P50 (ms) | C -O3 P50 (ms) | Rust P50 (ms) | C/li | Rust/li | C `-march=native`/C |
|---|---|---|---|---|---|---|
| `int_loop_sum` | 0.460 | 0.538 | 0.616 | 1.169 | 1.338 | 0.545 |
| `fib_rec` | 0.293 | 0.343 | 0.483 | 1.172 | 1.649 | 0.989 |
| `arith_mix` | 1.004 | 1.116 | 1.275 | 1.111 | 1.270 | 0.986 |
| `branch_heavy` | 0.554 | 0.602 | 0.803 | 1.088 | 1.450 | 0.961 |
| Geometric mean | — | — | — | 1.134355 | 1.419829 | — |

Against the numeric criteria in `docs/benchmarks/README.md` §4.1, this supplementary set meets them: geometric mean >1.00 against both C `-O3` and Rust, and no single case below 0.95. The formal suite gate is **not evaluated** because none of the ten benchmark suite v1 kernels is implemented; see `docs/benchmarks/README.md` §4.2 for the blocking language features.

## 4. Cold Compile (1,000,000 Lines)

Generated source: 1,000,004 lines, 25,680,631 bytes. Each sample runs a fresh `li` process; `build` uses `--no-cache`. Five samples per command on the environment above.

| Command | min (s) | P50 (s) | P95 (s) | P99 (s) | max (s) | peak child RSS (KB) |
|---|---|---|---|---|---|---|
| `li check` (diagnostic) | 0.870 | 0.875 | 1.036 | 1.042 | 1.044 | 417,860 |
| `li build --no-cache` | 1.806 | 1.834 | 1.901 | 1.914 | 1.917 | 472,180 |

Against the thresholds in `docs/benchmarks/README.md` §5.1 (P95 ≤ 5.0 s and peak RSS ≤ 512,000 KB), this run passes with the recorded margin.

## 5. Incremental Compile (60,000 Lines)

Project: 60,000 lines, 7,501 functions; cold build 0.097 s. Cache priming: cold build + image-hit rebuild; one unmeasured modification populates function-level cache entries (108.47 ms, 0/7,501 reused). Then 20 measured modifications, each changing one constant in a different function body and rebuilding to the same output in a fresh process.

| Metric | Value |
|---|---|
| P50 | 86.91 ms |
| P95 | 88.90 ms |
| P99 | 90.04 ms |
| min / max | 83.73 ms / 90.33 ms |
| Cache reuse per measured sample | 7,499 / 7,501 functions (all 20 samples) |

Against the threshold in `docs/benchmarks/README.md` §5.2 (P95 < 100 ms with cache state recorded), this run passes. The unmeasured warm-up modification is recorded separately in `incremental-compile.json`.

## 6. Limits of This Evidence

- The runtime measurements cover only the four supplementary microbenchmarks; none of the ten benchmark suite v1 kernels is implemented, so the formal runtime performance gate remains unevaluated (see `docs/benchmarks/README.md` §4.2).
- Measurements were taken on a container host with 4-CPU affinity and ~8.2 GiB RAM, not on a separately provisioned physical benchmark machine; exact kernel, CPU model, compiler versions, and commands are recorded above.
- These results cover x86_64 Linux only; Tier 2/3 targets remain unverified on real hardware.
