# li_embedded_uart

- Category: `embedded`
- Subcategory: `uart`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the embedded/uart subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `uart_compute(x: i32, y: i32) -> i32` (alias `串口计算`): computes the uart metric.
- `uart_verify(x: i32, y: i32, expected: i32) -> i32` (alias `串口校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/embedded/uart/li_embedded_uart`
- `li pkg test libs/embedded/uart/li_embedded_uart`
- `li pkg build libs/embedded/uart/li_embedded_uart` (after signing the lockfile)
