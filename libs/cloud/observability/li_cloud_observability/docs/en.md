# li_cloud_observability

- Category: `cloud`
- Subcategory: `observability`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the cloud/observability subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `observability_compute(x: i32, y: i32) -> i32` (alias `可观测计算`): computes the observability metric.
- `observability_verify(x: i32, y: i32, expected: i32) -> i32` (alias `可观测校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/cloud/observability/li_cloud_observability`
- `li pkg test libs/cloud/observability/li_cloud_observability`
- `li pkg build libs/cloud/observability/li_cloud_observability` (after signing the lockfile)
