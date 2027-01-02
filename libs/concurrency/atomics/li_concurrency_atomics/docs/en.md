# li_concurrency_atomics

- Category: `concurrency`
- Subcategory: `atomics`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the concurrency/atomics subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `atomics_compute(x: i32, y: i32) -> i32` (alias `原子操作计算`): computes the atomics metric.
- `atomics_verify(x: i32, y: i32, expected: i32) -> i32` (alias `原子操作校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/concurrency/atomics/li_concurrency_atomics`
- `li pkg test libs/concurrency/atomics/li_concurrency_atomics`
- `li pkg build libs/concurrency/atomics/li_concurrency_atomics` (after signing the lockfile)
