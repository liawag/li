# li_science_chem

- Category: `science`
- Subcategory: `chem`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the science/chem subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `chem_compute(x: i32, y: i32) -> i32` (alias `化学计算`): computes the chem metric.
- `chem_verify(x: i32, y: i32, expected: i32) -> i32` (alias `化学校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/science/chem/li_science_chem`
- `li pkg test libs/science/chem/li_science_chem`
- `li pkg build libs/science/chem/li_science_chem` (after signing the lockfile)
