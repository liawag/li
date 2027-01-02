# li_testing_integration

- Category: `testing`
- Subcategory: `integration`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the testing/integration subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `integration_compute(x: i32, y: i32) -> i32` (alias `集成测试计算`): computes the integration metric.
- `integration_verify(x: i32, y: i32, expected: i32) -> i32` (alias `集成测试校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/testing/integration/li_testing_integration`
- `li pkg test libs/testing/integration/li_testing_integration`
- `li pkg build libs/testing/integration/li_testing_integration` (after signing the lockfile)
