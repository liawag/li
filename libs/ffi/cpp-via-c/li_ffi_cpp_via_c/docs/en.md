# li_ffi_cpp_via_c

- Category: `ffi`
- Subcategory: `cpp-via-c`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the ffi/cpp-via-c subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `cpp_via_c_compute(x: i32, y: i32) -> i32` (alias `跨语言桥接计算`): computes the cpp-via-c metric.
- `cpp_via_c_verify(x: i32, y: i32, expected: i32) -> i32` (alias `跨语言桥接校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/ffi/cpp-via-c/li_ffi_cpp_via_c`
- `li pkg test libs/ffi/cpp-via-c/li_ffi_cpp_via_c`
- `li pkg build libs/ffi/cpp-via-c/li_ffi_cpp_via_c` (after signing the lockfile)
