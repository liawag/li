# li_testing_mock

- Category: `testing`
- Subcategory: `mock`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the testing/mock subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `mock_compute(x: i32, y: i32) -> i32` (alias `模拟计算`): computes the mock metric.
- `mock_verify(x: i32, y: i32, expected: i32) -> i32` (alias `模拟校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/testing/mock/li_testing_mock`
- `li pkg test libs/testing/mock/li_testing_mock`
- `li pkg build libs/testing/mock/li_testing_mock` (after signing the lockfile)
