# li_compute_optimization

- Category: `compute`
- Subcategory: `optimization`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the compute/optimization subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `optimization_compute(x: i32, y: i32) -> i32` (alias `优化计算`): computes the optimization metric.
- `optimization_verify(x: i32, y: i32, expected: i32) -> i32` (alias `优化校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/compute/optimization/li_compute_optimization`
- `li pkg test libs/compute/optimization/li_compute_optimization`
- `li pkg build libs/compute/optimization/li_compute_optimization` (after signing the lockfile)
