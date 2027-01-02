# li_science_plotting

- Category: `science`
- Subcategory: `plotting`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the science/plotting subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `plotting_compute(x: i32, y: i32) -> i32` (alias `绘图计算`): computes the plotting metric.
- `plotting_verify(x: i32, y: i32, expected: i32) -> i32` (alias `绘图校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/science/plotting/li_science_plotting`
- `li pkg test libs/science/plotting/li_science_plotting`
- `li pkg build libs/science/plotting/li_science_plotting` (after signing the lockfile)
