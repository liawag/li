# li_tooling_debugger

- Category: `tooling`
- Subcategory: `debugger`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the tooling/debugger subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `debugger_compute(x: i32, y: i32) -> i32` (alias `调试器计算`): computes the debugger metric.
- `debugger_verify(x: i32, y: i32, expected: i32) -> i32` (alias `调试器校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/tooling/debugger/li_tooling_debugger`
- `li pkg test libs/tooling/debugger/li_tooling_debugger`
- `li pkg build libs/tooling/debugger/li_tooling_debugger` (after signing the lockfile)
