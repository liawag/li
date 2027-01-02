# li_ffi_bindgen

- Category: `ffi`
- Subcategory: `bindgen`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the ffi/bindgen subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `bindgen_compute(x: i32, y: i32) -> i32` (alias `绑定生成计算`): computes the bindgen metric.
- `bindgen_verify(x: i32, y: i32, expected: i32) -> i32` (alias `绑定生成校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/ffi/bindgen/li_ffi_bindgen`
- `li pkg test libs/ffi/bindgen/li_ffi_bindgen`
- `li pkg build libs/ffi/bindgen/li_ffi_bindgen` (after signing the lockfile)
