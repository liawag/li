# li_cloud_containers

- Category: `cloud`
- Subcategory: `containers`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the cloud/containers subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `containers_compute(x: i32, y: i32) -> i32` (alias `容器计算`): computes the containers metric.
- `containers_verify(x: i32, y: i32, expected: i32) -> i32` (alias `容器校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/cloud/containers/li_cloud_containers`
- `li pkg test libs/cloud/containers/li_cloud_containers`
- `li pkg build libs/cloud/containers/li_cloud_containers` (after signing the lockfile)
