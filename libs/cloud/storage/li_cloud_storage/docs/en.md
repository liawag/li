# li_cloud_storage

- Category: `cloud`
- Subcategory: `storage`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the cloud/storage subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `storage_compute(x: i32, y: i32) -> i32` (alias `存储计算`): computes the storage metric.
- `storage_verify(x: i32, y: i32, expected: i32) -> i32` (alias `存储校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/cloud/storage/li_cloud_storage`
- `li pkg test libs/cloud/storage/li_cloud_storage`
- `li pkg build libs/cloud/storage/li_cloud_storage` (after signing the lockfile)
