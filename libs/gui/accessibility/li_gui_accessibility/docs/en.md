# li_gui_accessibility

- Category: `gui`
- Subcategory: `accessibility`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the gui/accessibility subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `accessibility_compute(x: i32, y: i32) -> i32` (alias `无障碍计算`): computes the accessibility metric.
- `accessibility_verify(x: i32, y: i32, expected: i32) -> i32` (alias `无障碍校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/gui/accessibility/li_gui_accessibility`
- `li pkg test libs/gui/accessibility/li_gui_accessibility`
- `li pkg build libs/gui/accessibility/li_gui_accessibility` (after signing the lockfile)
