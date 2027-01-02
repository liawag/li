# li_tooling_formatter

- Category: `tooling`
- Subcategory: `formatter`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the tooling/formatter subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `formatter_compute(x: i32, y: i32) -> i32` (alias `格式化器计算`): computes the formatter metric.
- `formatter_verify(x: i32, y: i32, expected: i32) -> i32` (alias `格式化器校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/tooling/formatter/li_tooling_formatter`
- `li pkg test libs/tooling/formatter/li_tooling_formatter`
- `li pkg build libs/tooling/formatter/li_tooling_formatter` (after signing the lockfile)
