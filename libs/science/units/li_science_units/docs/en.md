# li_science_units

- Category: `science`
- Subcategory: `units`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the science/units subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `units_compute(x: i32, y: i32) -> i32` (alias `单位计算`): computes the units metric.
- `units_verify(x: i32, y: i32, expected: i32) -> i32` (alias `单位校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/science/units/li_science_units`
- `li pkg test libs/science/units/li_science_units`
- `li pkg build libs/science/units/li_science_units` (after signing the lockfile)
