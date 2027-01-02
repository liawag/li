# li_automation_logging

- Category: `automation`
- Subcategory: `logging`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the automation/logging subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `logging_compute(x: i32, y: i32) -> i32` (alias `日志计算`): computes the logging metric.
- `logging_verify(x: i32, y: i32, expected: i32) -> i32` (alias `日志校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/automation/logging/li_automation_logging`
- `li pkg test libs/automation/logging/li_automation_logging`
- `li pkg build libs/automation/logging/li_automation_logging` (after signing the lockfile)
