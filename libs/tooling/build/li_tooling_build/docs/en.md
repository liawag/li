# li_tooling_build

- Category: `tooling`
- Subcategory: `build`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the tooling/build subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `build_compute(x: i32, y: i32) -> i32` (alias `构建计算`): computes the build metric.
- `build_verify(x: i32, y: i32, expected: i32) -> i32` (alias `构建校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/tooling/build/li_tooling_build`
- `li pkg test libs/tooling/build/li_tooling_build`
- `li pkg build libs/tooling/build/li_tooling_build` (after signing the lockfile)
