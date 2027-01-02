# li_automation_scheduling

- Category: `automation`
- Subcategory: `scheduling`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the automation/scheduling subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `scheduling_compute(x: i32, y: i32) -> i32` (alias `调度计算`): computes the scheduling metric.
- `scheduling_verify(x: i32, y: i32, expected: i32) -> i32` (alias `调度校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/automation/scheduling/li_automation_scheduling`
- `li pkg test libs/automation/scheduling/li_automation_scheduling`
- `li pkg build libs/automation/scheduling/li_automation_scheduling` (after signing the lockfile)
