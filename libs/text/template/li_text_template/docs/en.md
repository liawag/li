# li_text_template

- Category: `text`
- Subcategory: `template`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the text/template subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `template_compute(x: i32, y: i32) -> i32` (alias `模板计算`): computes the template metric.
- `template_verify(x: i32, y: i32, expected: i32) -> i32` (alias `模板校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/text/template/li_text_template`
- `li pkg test libs/text/template/li_text_template`
- `li pkg build libs/text/template/li_text_template` (after signing the lockfile)
