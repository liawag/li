# li_gui_events

- Category: `gui`
- Subcategory: `events`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the gui/events subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `events_compute(x: i32, y: i32) -> i32` (alias `事件计算`): computes the events metric.
- `events_verify(x: i32, y: i32, expected: i32) -> i32` (alias `事件校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/gui/events/li_gui_events`
- `li pkg test libs/gui/events/li_gui_events`
- `li pkg build libs/gui/events/li_gui_events` (after signing the lockfile)
