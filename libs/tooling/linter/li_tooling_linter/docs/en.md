# li_tooling_linter

- Category: `tooling`
- Subcategory: `linter`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the tooling/linter subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `linter_compute(x: i32, y: i32) -> i32` (alias `静态检查器计算`): computes the linter metric.
- `linter_verify(x: i32, y: i32, expected: i32) -> i32` (alias `静态检查器校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/tooling/linter/li_tooling_linter`
- `li pkg test libs/tooling/linter/li_tooling_linter`
- `li pkg build libs/tooling/linter/li_tooling_linter` (after signing the lockfile)
