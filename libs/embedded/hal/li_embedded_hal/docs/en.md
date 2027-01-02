# li_embedded_hal

- Category: `embedded`
- Subcategory: `hal`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the embedded/hal subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `hal_compute(x: i32, y: i32) -> i32` (alias `硬件抽象计算`): computes the hal metric.
- `hal_verify(x: i32, y: i32, expected: i32) -> i32` (alias `硬件抽象校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/embedded/hal/li_embedded_hal`
- `li pkg test libs/embedded/hal/li_embedded_hal`
- `li pkg build libs/embedded/hal/li_embedded_hal` (after signing the lockfile)
