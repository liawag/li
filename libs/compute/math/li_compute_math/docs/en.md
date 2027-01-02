# li_compute_math

- Category: `compute`
- Subcategory: `math`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the compute/math subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `math_compute(x: i32, y: i32) -> i32` (alias `数学计算`): computes the math metric.
- `math_verify(x: i32, y: i32, expected: i32) -> i32` (alias `数学校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/compute/math/li_compute_math`
- `li pkg test libs/compute/math/li_compute_math`
- `li pkg build libs/compute/math/li_compute_math` (after signing the lockfile)
