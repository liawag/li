# li_cloud_serverless

- Category: `cloud`
- Subcategory: `serverless`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the cloud/serverless subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `serverless_compute(x: i32, y: i32) -> i32` (alias `无服务器计算`): computes the serverless metric.
- `serverless_verify(x: i32, y: i32, expected: i32) -> i32` (alias `无服务器校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/cloud/serverless/li_cloud_serverless`
- `li pkg test libs/cloud/serverless/li_cloud_serverless`
- `li pkg build libs/cloud/serverless/li_cloud_serverless` (after signing the lockfile)
