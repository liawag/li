# li_science_statistics

- Category: `science`
- Subcategory: `statistics`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the science/statistics subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `statistics_compute(x: i32, y: i32) -> i32` (alias `统计汇总计算`): computes the statistics metric.
- `statistics_verify(x: i32, y: i32, expected: i32) -> i32` (alias `统计汇总校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/science/statistics/li_science_statistics`
- `li pkg test libs/science/statistics/li_science_statistics`
- `li pkg build libs/science/statistics/li_science_statistics` (after signing the lockfile)
