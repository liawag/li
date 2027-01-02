# li_gui_widgets

- Category: `gui`
- Subcategory: `widgets`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the gui/widgets subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `widgets_compute(x: i32, y: i32) -> i32` (alias `控件计算`): computes the widgets metric.
- `widgets_verify(x: i32, y: i32, expected: i32) -> i32` (alias `控件校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/gui/widgets/li_gui_widgets`
- `li pkg test libs/gui/widgets/li_gui_widgets`
- `li pkg build libs/gui/widgets/li_gui_widgets` (after signing the lockfile)
