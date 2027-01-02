# li_testing_benchmark

- Category: `testing`
- Subcategory: `benchmark`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the testing/benchmark subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `benchmark_compute(x: i32, y: i32) -> i32` (alias `基准测试计算`): computes the benchmark metric.
- `benchmark_verify(x: i32, y: i32, expected: i32) -> i32` (alias `基准测试校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/testing/benchmark/li_testing_benchmark`
- `li pkg test libs/testing/benchmark/li_testing_benchmark`
- `li pkg build libs/testing/benchmark/li_testing_benchmark` (after signing the lockfile)
