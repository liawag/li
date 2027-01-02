# li_data_csv

- Category: `data`
- Subcategory: `csv`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the data/csv subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `csv_compute(x: i32, y: i32) -> i32` (alias `表格文本计算`): computes the csv metric.
- `csv_verify(x: i32, y: i32, expected: i32) -> i32` (alias `表格文本校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/data/csv/li_data_csv`
- `li pkg test libs/data/csv/li_data_csv`
- `li pkg build libs/data/csv/li_data_csv` (after signing the lockfile)
