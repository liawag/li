# li_tooling_compiler

- Category: `tooling`
- Subcategory: `compiler`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the tooling/compiler subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `compiler_compute(x: i32, y: i32) -> i32` (alias `编译器计算`): computes the compiler metric.
- `compiler_verify(x: i32, y: i32, expected: i32) -> i32` (alias `编译器校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/tooling/compiler/li_tooling_compiler`
- `li pkg test libs/tooling/compiler/li_tooling_compiler`
- `li pkg build libs/tooling/compiler/li_tooling_compiler` (after signing the lockfile)
