# li_ffi_posix_bridge

- Category: `ffi`
- Subcategory: `posix-bridge`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the ffi/posix-bridge subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `posix_bridge_compute(x: i32, y: i32) -> i32` (alias `系统接口桥接计算`): computes the posix-bridge metric.
- `posix_bridge_verify(x: i32, y: i32, expected: i32) -> i32` (alias `系统接口桥接校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/ffi/posix-bridge/li_ffi_posix_bridge`
- `li pkg test libs/ffi/posix-bridge/li_ffi_posix_bridge`
- `li pkg build libs/ffi/posix-bridge/li_ffi_posix_bridge` (after signing the lockfile)
