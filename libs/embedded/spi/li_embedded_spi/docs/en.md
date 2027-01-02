# li_embedded_spi

- Category: `embedded`
- Subcategory: `spi`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the embedded/spi subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `spi_compute(x: i32, y: i32) -> i32` (alias `串行外设计算`): computes the spi metric.
- `spi_verify(x: i32, y: i32, expected: i32) -> i32` (alias `串行外设校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/embedded/spi/li_embedded_spi`
- `li pkg test libs/embedded/spi/li_embedded_spi`
- `li pkg build libs/embedded/spi/li_embedded_spi` (after signing the lockfile)
