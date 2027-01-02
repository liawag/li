# li_text_formatting

- Category: `text`
- Subcategory: `formatting`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the text/formatting subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `formatting_compute(x: i32, y: i32) -> i32` (alias `格式化计算`): computes the formatting metric.
- `formatting_verify(x: i32, y: i32, expected: i32) -> i32` (alias `格式化校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/text/formatting/li_text_formatting`
- `li pkg test libs/text/formatting/li_text_formatting`
- `li pkg build libs/text/formatting/li_text_formatting` (after signing the lockfile)
