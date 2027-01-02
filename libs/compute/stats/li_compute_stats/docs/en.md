# li_compute_stats

- Category: `compute`
- Subcategory: `stats`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the compute/stats subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `stats_compute(x: i32, y: i32) -> i32` (alias `统计计算`): computes the stats metric.
- `stats_verify(x: i32, y: i32, expected: i32) -> i32` (alias `统计校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/compute/stats/li_compute_stats`
- `li pkg test libs/compute/stats/li_compute_stats`
- `li pkg build libs/compute/stats/li_compute_stats` (after signing the lockfile)
