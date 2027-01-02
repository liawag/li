# li_automation_ci

- Category: `automation`
- Subcategory: `ci`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the automation/ci subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `ci_compute(x: i32, y: i32) -> i32` (alias `持续集成计算`): computes the ci metric.
- `ci_verify(x: i32, y: i32, expected: i32) -> i32` (alias `持续集成校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/automation/ci/li_automation_ci`
- `li pkg test libs/automation/ci/li_automation_ci`
- `li pkg build libs/automation/ci/li_automation_ci` (after signing the lockfile)
