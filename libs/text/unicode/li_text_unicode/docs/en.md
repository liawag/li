# li_text_unicode

- Category: `text`
- Subcategory: `unicode`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the text/unicode subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `unicode_compute(x: i32, y: i32) -> i32` (alias `统一编码计算`): computes the unicode metric.
- `unicode_verify(x: i32, y: i32, expected: i32) -> i32` (alias `统一编码校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/text/unicode/li_text_unicode`
- `li pkg test libs/text/unicode/li_text_unicode`
- `li pkg build libs/text/unicode/li_text_unicode` (after signing the lockfile)
