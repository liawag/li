# li_embedded_rtos

- Category: `embedded`
- Subcategory: `rtos`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the embedded/rtos subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `rtos_compute(x: i32, y: i32) -> i32` (alias `实时系统计算`): computes the rtos metric.
- `rtos_verify(x: i32, y: i32, expected: i32) -> i32` (alias `实时系统校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/embedded/rtos/li_embedded_rtos`
- `li pkg test libs/embedded/rtos/li_embedded_rtos`
- `li pkg build libs/embedded/rtos/li_embedded_rtos` (after signing the lockfile)
