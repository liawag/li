# li_system_process

- Category: `system`
- Subcategory: `process`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the system/process subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `process_compute(x: i32, y: i32) -> i32` (alias `进程计算`): computes the process metric.
- `process_verify(x: i32, y: i32, expected: i32) -> i32` (alias `进程校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/system/process/li_system_process`
- `li pkg test libs/system/process/li_system_process`
- `li pkg build libs/system/process/li_system_process` (after signing the lockfile)
