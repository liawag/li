# li_ffi_c_abi

- Category: `ffi`
- Subcategory: `c-abi`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the ffi/c-abi subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `c_abi_compute(x: i32, y: i32) -> i32` (alias `跨语言接口计算`): computes the c-abi metric.
- `c_abi_verify(x: i32, y: i32, expected: i32) -> i32` (alias `跨语言接口校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/ffi/c-abi/li_ffi_c_abi`
- `li pkg test libs/ffi/c-abi/li_ffi_c_abi`
- `li pkg build libs/ffi/c-abi/li_ffi_c_abi` (after signing the lockfile)
