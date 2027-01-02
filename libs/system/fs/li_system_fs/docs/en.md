# li_system_fs

- Category: `system`
- Subcategory: `fs`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the system/fs subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `fs_compute(x: i32, y: i32) -> i32` (alias `文件系统计算`): computes the fs metric.
- `fs_verify(x: i32, y: i32, expected: i32) -> i32` (alias `文件系统校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/system/fs/li_system_fs`
- `li pkg test libs/system/fs/li_system_fs`
- `li pkg build libs/system/fs/li_system_fs` (after signing the lockfile)
