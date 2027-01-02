# li_compute_numeric

- Category: `compute`
- Subcategory: `numeric`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the compute/numeric subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `numeric_compute(x: i32, y: i32) -> i32` (alias `数值计算计算`): computes the numeric metric.
- `numeric_verify(x: i32, y: i32, expected: i32) -> i32` (alias `数值计算校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/compute/numeric/li_compute_numeric`
- `li pkg test libs/compute/numeric/li_compute_numeric`
- `li pkg build libs/compute/numeric/li_compute_numeric` (after signing the lockfile)
