# li_system_signals

- Category: `system`
- Subcategory: `signals`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the system/signals subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `signals_compute(x: i32, y: i32) -> i32` (alias `信号计算`): computes the signals metric.
- `signals_verify(x: i32, y: i32, expected: i32) -> i32` (alias `信号校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/system/signals/li_system_signals`
- `li pkg test libs/system/signals/li_system_signals`
- `li pkg build libs/system/signals/li_system_signals` (after signing the lockfile)
