# li_automation_config

- Category: `automation`
- Subcategory: `config`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the automation/config subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `config_compute(x: i32, y: i32) -> i32` (alias `配置计算`): computes the config metric.
- `config_verify(x: i32, y: i32, expected: i32) -> i32` (alias `配置校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/automation/config/li_automation_config`
- `li pkg test libs/automation/config/li_automation_config`
- `li pkg build libs/automation/config/li_automation_config` (after signing the lockfile)
