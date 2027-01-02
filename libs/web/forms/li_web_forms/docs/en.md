# li_web_forms

- Category: `web`
- Subcategory: `forms`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the web/forms subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `forms_compute(x: i32, y: i32) -> i32` (alias `表单计算`): computes the forms metric.
- `forms_verify(x: i32, y: i32, expected: i32) -> i32` (alias `表单校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/web/forms/li_web_forms`
- `li pkg test libs/web/forms/li_web_forms`
- `li pkg build libs/web/forms/li_web_forms` (after signing the lockfile)
