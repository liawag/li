# li_text_regex

- Category: `text`
- Subcategory: `regex`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the text/regex subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `regex_compute(x: i32, y: i32) -> i32` (alias `正则计算`): computes the regex metric.
- `regex_verify(x: i32, y: i32, expected: i32) -> i32` (alias `正则校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/text/regex/li_text_regex`
- `li pkg test libs/text/regex/li_text_regex`
- `li pkg build libs/text/regex/li_text_regex` (after signing the lockfile)
