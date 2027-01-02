# li_embedded_i2c

- Category: `embedded`
- Subcategory: `i2c`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the embedded/i2c subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `i2c_compute(x: i32, y: i32) -> i32` (alias `集成电路总线计算`): computes the i2c metric.
- `i2c_verify(x: i32, y: i32, expected: i32) -> i32` (alias `集成电路总线校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/embedded/i2c/li_embedded_i2c`
- `li pkg test libs/embedded/i2c/li_embedded_i2c`
- `li pkg build libs/embedded/i2c/li_embedded_i2c` (after signing the lockfile)
