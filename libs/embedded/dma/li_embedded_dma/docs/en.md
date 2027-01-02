# li_embedded_dma

- Category: `embedded`
- Subcategory: `dma`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the embedded/dma subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `dma_compute(x: i32, y: i32) -> i32` (alias `直接内存计算`): computes the dma metric.
- `dma_verify(x: i32, y: i32, expected: i32) -> i32` (alias `直接内存校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/embedded/dma/li_embedded_dma`
- `li pkg test libs/embedded/dma/li_embedded_dma`
- `li pkg build libs/embedded/dma/li_embedded_dma` (after signing the lockfile)
