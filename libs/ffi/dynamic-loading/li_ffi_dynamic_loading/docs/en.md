# li_ffi_dynamic_loading

- Category: `ffi`
- Subcategory: `dynamic-loading`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the ffi/dynamic-loading subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `dynamic_loading_compute(x: i32, y: i32) -> i32` (alias `动态加载计算`): computes the dynamic-loading metric.
- `dynamic_loading_verify(x: i32, y: i32, expected: i32) -> i32` (alias `动态加载校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/ffi/dynamic-loading/li_ffi_dynamic_loading`
- `li pkg test libs/ffi/dynamic-loading/li_ffi_dynamic_loading`
- `li pkg build libs/ffi/dynamic-loading/li_ffi_dynamic_loading` (after signing the lockfile)
