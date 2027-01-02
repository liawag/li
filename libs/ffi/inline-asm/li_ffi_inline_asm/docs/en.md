# li_ffi_inline_asm

- Category: `ffi`
- Subcategory: `inline-asm`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the ffi/inline-asm subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `inline_asm_compute(x: i32, y: i32) -> i32` (alias `内联汇编计算`): computes the inline-asm metric.
- `inline_asm_verify(x: i32, y: i32, expected: i32) -> i32` (alias `内联汇编校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/ffi/inline-asm/li_ffi_inline_asm`
- `li pkg test libs/ffi/inline-asm/li_ffi_inline_asm`
- `li pkg build libs/ffi/inline-asm/li_ffi_inline_asm` (after signing the lockfile)
