# li_embedded_gpio

- Category: `embedded`
- Subcategory: `gpio`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the embedded/gpio subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `gpio_compute(x: i32, y: i32) -> i32` (alias `通用输入输出计算`): computes the gpio metric.
- `gpio_verify(x: i32, y: i32, expected: i32) -> i32` (alias `通用输入输出校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/embedded/gpio/li_embedded_gpio`
- `li pkg test libs/embedded/gpio/li_embedded_gpio`
- `li pkg build libs/embedded/gpio/li_embedded_gpio` (after signing the lockfile)
