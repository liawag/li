# li_compute_linear_algebra

- Category: `compute`
- Subcategory: `linear-algebra`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the compute/linear-algebra subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `linear_algebra_compute(x: i32, y: i32) -> i32` (alias `线性代数计算`): computes the linear-algebra metric.
- `linear_algebra_verify(x: i32, y: i32, expected: i32) -> i32` (alias `线性代数校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/compute/linear-algebra/li_compute_linear_algebra`
- `li pkg test libs/compute/linear-algebra/li_compute_linear_algebra`
- `li pkg build libs/compute/linear-algebra/li_compute_linear_algebra` (after signing the lockfile)
