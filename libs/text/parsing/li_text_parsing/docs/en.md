# li_text_parsing

- Category: `text`
- Subcategory: `parsing`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the text/parsing subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `parsing_compute(x: i32, y: i32) -> i32` (alias `语法解析计算`): computes the parsing metric.
- `parsing_verify(x: i32, y: i32, expected: i32) -> i32` (alias `语法解析校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/text/parsing/li_text_parsing`
- `li pkg test libs/text/parsing/li_text_parsing`
- `li pkg build libs/text/parsing/li_text_parsing` (after signing the lockfile)
