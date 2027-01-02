# li_concurrency_parallel

- Category: `concurrency`
- Subcategory: `parallel`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the concurrency/parallel subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `parallel_compute(x: i32, y: i32) -> i32` (alias `并行计算`): computes the parallel metric.
- `parallel_verify(x: i32, y: i32, expected: i32) -> i32` (alias `并行校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/concurrency/parallel/li_concurrency_parallel`
- `li pkg test libs/concurrency/parallel/li_concurrency_parallel`
- `li pkg build libs/concurrency/parallel/li_concurrency_parallel` (after signing the lockfile)
