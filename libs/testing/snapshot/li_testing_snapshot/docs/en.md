# li_testing_snapshot

- Category: `testing`
- Subcategory: `snapshot`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the testing/snapshot subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `snapshot_compute(x: i32, y: i32) -> i32` (alias `快照测试计算`): computes the snapshot metric.
- `snapshot_verify(x: i32, y: i32, expected: i32) -> i32` (alias `快照测试校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/testing/snapshot/li_testing_snapshot`
- `li pkg test libs/testing/snapshot/li_testing_snapshot`
- `li pkg build libs/testing/snapshot/li_testing_snapshot` (after signing the lockfile)
