# li_text_encoding

- Category: `text`
- Subcategory: `encoding`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the text/encoding subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `encoding_compute(x: i32, y: i32) -> i32` (alias `字符编码计算`): computes the encoding metric.
- `encoding_verify(x: i32, y: i32, expected: i32) -> i32` (alias `字符编码校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/text/encoding/li_text_encoding`
- `li pkg test libs/text/encoding/li_text_encoding`
- `li pkg build libs/text/encoding/li_text_encoding` (after signing the lockfile)
