# li_data_json

- Category: `data`
- Subcategory: `json`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the data/json subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `json_compute(x: i32, y: i32) -> i32` (alias `结构化数据计算`): computes the json metric.
- `json_verify(x: i32, y: i32, expected: i32) -> i32` (alias `结构化数据校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/data/json/li_data_json`
- `li pkg test libs/data/json/li_data_json`
- `li pkg build libs/data/json/li_data_json` (after signing the lockfile)
