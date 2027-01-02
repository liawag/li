# li_science_simulation

- Category: `science`
- Subcategory: `simulation`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the science/simulation subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `simulation_compute(x: i32, y: i32) -> i32` (alias `仿真计算`): computes the simulation metric.
- `simulation_verify(x: i32, y: i32, expected: i32) -> i32` (alias `仿真校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/science/simulation/li_science_simulation`
- `li pkg test libs/science/simulation/li_science_simulation`
- `li pkg build libs/science/simulation/li_science_simulation` (after signing the lockfile)
