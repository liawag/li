# 基准实测记录：2027-01-02（x86_64）

简体中文 | [English](README.md)

## 1. 环境

| 项目 | 值 |
|---|---|
| 宿主 | Linux x86_64，内核 `6.6.69-cube.guest.3.3.1.2-gb0027f4cd117` |
| CPU | AMD EPYC 9K65 192-Core Processor；宿主暴露 5 个逻辑 CPU，进程通过 `taskset -c 0-3` 限定到 CPU `0-3` |
| 内存 | 总计 8,627,816 kB（约 8.2 GiB） |
| 存储 | overlay 文件系统，测量时占用 3% |
| li | `li 1.0.0`（`build/li`，Clang 发布构建） |
| C | gcc/cc 13.3.0，`-std=c11 -O3`（主对比）；`-std=c11 -O3 -march=native`（单独记录） |
| Rust | rustc 1.99.1，`-C opt-level=3 -C debug-assertions=off -C overflow-checks=off --edition 2021` |
| Python | 3.11.1（计时驱动） |
| 并行 | 单进程串行采样；无并行基准 |

## 2. 命令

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

原始文件：`runtime/`（`metadata.txt`、`results.tsv`、`comparison.tsv`、`summary.txt`、`raw/*.tsv`）、`cold-compile.{txt,json}`、`incremental-compile.{txt,json}`、`runtime-console.txt`。

## 3. 补充运行微型基准（4 项）

这 4 项基准构成补充微型基准集，**不属于**基准集第一版的 10 项基准。四项在 `benchmarks/li/`、`benchmarks/c/` 与 `benchmarks/rust/` 中均提供 li、C、Rust 语义等价实现。数值为 5 次预热后 30 个计时样本的 P50 墙钟秒数；比值为参考实现 P50 / li P50（>1.00 表示 li 更快）。原始样本包含进程启动开销。

| 基准 | li P50（ms） | C -O3 P50（ms） | Rust P50（ms） | C/li | Rust/li | C `-march=native`/C |
|---|---|---|---|---|---|---|
| `int_loop_sum` | 0.460 | 0.538 | 0.616 | 1.169 | 1.338 | 0.545 |
| `fib_rec` | 0.293 | 0.343 | 0.483 | 1.172 | 1.649 | 0.989 |
| `arith_mix` | 1.004 | 1.116 | 1.275 | 1.111 | 1.270 | 0.986 |
| `branch_heavy` | 0.554 | 0.602 | 0.803 | 1.088 | 1.450 | 0.961 |
| 几何平均 | — | — | — | 1.134355 | 1.419829 | — |

按 `docs/benchmarks/README.zh-CN.md` §4.1 的数值标准，该补充集合满足要求：相对 C `-O3` 与 Rust 的几何平均均 >1.00，且无单项低于 0.95。正式套件门禁**未判定**，因为基准集第一版的 10 项基准均未实现；阻塞的语言特性见 `docs/benchmarks/README.zh-CN.md` §4.2。

## 4. 冷编译（1,000,000 行）

生成源码：1,000,004 行、25,680,631 字节。每个样本运行全新 `li` 进程；`build` 使用 `--no-cache`。每个命令在上述环境下采样 5 次。

| 命令 | min（s） | P50（s） | P95（s） | P99（s） | max（s） | 子进程峰值 RSS（KB） |
|---|---|---|---|---|---|---|
| `li check`（诊断指标） | 0.870 | 0.875 | 1.036 | 1.042 | 1.044 | 417,860 |
| `li build --no-cache` | 1.806 | 1.834 | 1.901 | 1.914 | 1.917 | 472,180 |

按 `docs/benchmarks/README.zh-CN.md` §5.1 的阈值（P95 ≤ 5.0 秒且峰值 RSS ≤ 512,000 KB），本次实测在记录余量内通过。

## 5. 增量编译（60,000 行）

工程：60,000 行、7,501 个函数；冷构建 0.097 秒。缓存预热：冷构建 + 整图命中重建；一次不计入统计的修改建立函数级缓存条目（108.47 毫秒，复用 0/7,501）。随后计量 20 次修改：每次修改不同函数体中的一个常量，并在新进程中重建到同一输出。

| 指标 | 值 |
|---|---|
| P50 | 86.91 ms |
| P95 | 88.90 ms |
| P99 | 90.04 ms |
| min / max | 83.73 ms / 90.33 ms |
| 每个计量样本的缓存复用 | 7,499 / 7,501 个函数（全部 20 个样本） |

按 `docs/benchmarks/README.zh-CN.md` §5.2 的阈值（P95 < 100 毫秒且记录缓存状态），本次实测通过。不计入统计的预热修改单独记录在 `incremental-compile.json`。

## 6. 本证据的边界

- 运行基准只覆盖 4 项补充微型基准；基准集第一版的 10 项基准均未实现，正式运行性能门禁仍未判定（见 `docs/benchmarks/README.zh-CN.md` §4.2）。
- 测量在 4 CPU 亲和、约 8.2 GiB 内存的容器宿主上完成，不是单独准备的物理基准机；内核、CPU 型号、编译器版本与命令已完整记录于上。
- 结果仅覆盖 x86_64 Linux；Tier 2/3 目标尚未在真实硬件验证。
