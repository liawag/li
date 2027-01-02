# li_concurrency_sync

- Category: `concurrency`
- Subcategory: `sync`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the concurrency/sync subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `sync_compute(x: i32, y: i32) -> i32` (alias `同步计算`): computes the sync metric.
- `sync_verify(x: i32, y: i32, expected: i32) -> i32` (alias `同步校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/concurrency/sync/li_concurrency_sync`
- `li pkg test libs/concurrency/sync/li_concurrency_sync`
- `li pkg build libs/concurrency/sync/li_concurrency_sync` (after signing the lockfile)
