# li_cloud_rpc

- Category: `cloud`
- Subcategory: `rpc`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the cloud/rpc subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `rpc_compute(x: i32, y: i32) -> i32` (alias `远程调用计算`): computes the rpc metric.
- `rpc_verify(x: i32, y: i32, expected: i32) -> i32` (alias `远程调用校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/cloud/rpc/li_cloud_rpc`
- `li pkg test libs/cloud/rpc/li_cloud_rpc`
- `li pkg build libs/cloud/rpc/li_cloud_rpc` (after signing the lockfile)
