# li_gui_layout

- Category: `gui`
- Subcategory: `layout`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the gui/layout subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `layout_compute(x: i32, y: i32) -> i32` (alias `布局计算`): computes the layout metric.
- `layout_verify(x: i32, y: i32, expected: i32) -> i32` (alias `布局校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/gui/layout/li_gui_layout`
- `li pkg test libs/gui/layout/li_gui_layout`
- `li pkg build libs/gui/layout/li_gui_layout` (after signing the lockfile)
