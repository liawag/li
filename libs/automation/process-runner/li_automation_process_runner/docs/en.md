# li_automation_process_runner

- Category: `automation`
- Subcategory: `process-runner`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the automation/process-runner subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `process_runner_compute(x: i32, y: i32) -> i32` (alias `进程运行器计算`): computes the process-runner metric.
- `process_runner_verify(x: i32, y: i32, expected: i32) -> i32` (alias `进程运行器校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/automation/process-runner/li_automation_process_runner`
- `li pkg test libs/automation/process-runner/li_automation_process_runner`
- `li pkg build libs/automation/process-runner/li_automation_process_runner` (after signing the lockfile)
