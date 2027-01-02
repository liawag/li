# li_system_os_info

- Category: `system`
- Subcategory: `os-info`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the system/os-info subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `os_info_compute(x: i32, y: i32) -> i32` (alias `系统信息计算`): computes the os-info metric.
- `os_info_verify(x: i32, y: i32, expected: i32) -> i32` (alias `系统信息校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/system/os-info/li_system_os_info`
- `li pkg test libs/system/os-info/li_system_os_info`
- `li pkg build libs/system/os-info/li_system_os_info` (after signing the lockfile)
