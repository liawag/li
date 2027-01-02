# li_gui_rendering

- Category: `gui`
- Subcategory: `rendering`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the gui/rendering subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `rendering_compute(x: i32, y: i32) -> i32` (alias `渲染计算`): computes the rendering metric.
- `rendering_verify(x: i32, y: i32, expected: i32) -> i32` (alias `渲染校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/gui/rendering/li_gui_rendering`
- `li pkg test libs/gui/rendering/li_gui_rendering`
- `li pkg build libs/gui/rendering/li_gui_rendering` (after signing the lockfile)
