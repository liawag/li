# li_gui_windowing

- Category: `gui`
- Subcategory: `windowing`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the gui/windowing subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `windowing_compute(x: i32, y: i32) -> i32` (alias `窗口计算`): computes the windowing metric.
- `windowing_verify(x: i32, y: i32, expected: i32) -> i32` (alias `窗口校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/gui/windowing/li_gui_windowing`
- `li pkg test libs/gui/windowing/li_gui_windowing`
- `li pkg build libs/gui/windowing/li_gui_windowing` (after signing the lockfile)
