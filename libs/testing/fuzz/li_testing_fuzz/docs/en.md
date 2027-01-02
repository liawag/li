# li_testing_fuzz

- Category: `testing`
- Subcategory: `fuzz`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the testing/fuzz subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `fuzz_compute(x: i32, y: i32) -> i32` (alias `模糊测试计算`): computes the fuzz metric.
- `fuzz_verify(x: i32, y: i32, expected: i32) -> i32` (alias `模糊测试校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/testing/fuzz/li_testing_fuzz`
- `li pkg test libs/testing/fuzz/li_testing_fuzz`
- `li pkg build libs/testing/fuzz/li_testing_fuzz` (after signing the lockfile)
