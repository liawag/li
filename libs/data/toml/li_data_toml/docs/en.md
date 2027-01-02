# li_data_toml

- Category: `data`
- Subcategory: `toml`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the data/toml subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `toml_compute(x: i32, y: i32) -> i32` (alias `清单文本计算`): computes the toml metric.
- `toml_verify(x: i32, y: i32, expected: i32) -> i32` (alias `清单文本校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/data/toml/li_data_toml`
- `li pkg test libs/data/toml/li_data_toml`
- `li pkg build libs/data/toml/li_data_toml` (after signing the lockfile)
