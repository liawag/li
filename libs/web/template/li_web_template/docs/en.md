# li_web_template

- Category: `web`
- Subcategory: `template`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the web/template subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `template_compute(x: i32, y: i32) -> i32` (alias `模板计算`): computes the template metric.
- `template_verify(x: i32, y: i32, expected: i32) -> i32` (alias `模板校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/web/template/li_web_template`
- `li pkg test libs/web/template/li_web_template`
- `li pkg build libs/web/template/li_web_template` (after signing the lockfile)
