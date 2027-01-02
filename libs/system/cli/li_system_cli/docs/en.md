# li_system_cli

- Category: `system`
- Subcategory: `cli`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the system/cli subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `cli_compute(x: i32, y: i32) -> i32` (alias `命令行计算`): computes the cli metric.
- `cli_verify(x: i32, y: i32, expected: i32) -> i32` (alias `命令行校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/system/cli/li_system_cli`
- `li pkg test libs/system/cli/li_system_cli`
- `li pkg build libs/system/cli/li_system_cli` (after signing the lockfile)
