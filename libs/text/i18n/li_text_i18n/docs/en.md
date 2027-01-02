# li_text_i18n

- Category: `text`
- Subcategory: `i18n`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the text/i18n subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `i18n_compute(x: i32, y: i32) -> i32` (alias `国际化计算`): computes the i18n metric.
- `i18n_verify(x: i32, y: i32, expected: i32) -> i32` (alias `国际化校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/text/i18n/li_text_i18n`
- `li pkg test libs/text/i18n/li_text_i18n`
- `li pkg build libs/text/i18n/li_text_i18n` (after signing the lockfile)
