# li_tooling_package_manager

- Category: `tooling`
- Subcategory: `package-manager`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the tooling/package-manager subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `package_manager_compute(x: i32, y: i32) -> i32` (alias `包管理计算`): computes the package-manager metric.
- `package_manager_verify(x: i32, y: i32, expected: i32) -> i32` (alias `包管理校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/tooling/package-manager/li_tooling_package_manager`
- `li pkg test libs/tooling/package-manager/li_tooling_package_manager`
- `li pkg build libs/tooling/package-manager/li_tooling_package_manager` (after signing the lockfile)
