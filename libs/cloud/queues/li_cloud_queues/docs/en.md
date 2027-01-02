# li_cloud_queues

- Category: `cloud`
- Subcategory: `queues`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the cloud/queues subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `queues_compute(x: i32, y: i32) -> i32` (alias `队列计算`): computes the queues metric.
- `queues_verify(x: i32, y: i32, expected: i32) -> i32` (alias `队列校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/cloud/queues/li_cloud_queues`
- `li pkg test libs/cloud/queues/li_cloud_queues`
- `li pkg build libs/cloud/queues/li_cloud_queues` (after signing the lockfile)
