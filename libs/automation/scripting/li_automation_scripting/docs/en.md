# li_automation_scripting

- Category: `automation`
- Subcategory: `scripting`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the automation/scripting subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `scripting_compute(x: i32, y: i32) -> i32` (alias `脚本计算`): computes the scripting metric.
- `scripting_verify(x: i32, y: i32, expected: i32) -> i32` (alias `脚本校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/automation/scripting/li_automation_scripting`
- `li pkg test libs/automation/scripting/li_automation_scripting`
- `li pkg build libs/automation/scripting/li_automation_scripting` (after signing the lockfile)
