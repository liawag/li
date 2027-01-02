# li_testing_unit

- Category: `testing`
- Subcategory: `unit`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the testing/unit subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `unit_compute(x: i32, y: i32) -> i32` (alias `单元计算`): computes the unit metric.
- `unit_verify(x: i32, y: i32, expected: i32) -> i32` (alias `单元校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/testing/unit/li_testing_unit`
- `li pkg test libs/testing/unit/li_testing_unit`
- `li pkg build libs/testing/unit/li_testing_unit` (after signing the lockfile)
