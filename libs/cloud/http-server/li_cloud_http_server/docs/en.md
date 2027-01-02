# li_cloud_http_server

- Category: `cloud`
- Subcategory: `http-server`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the cloud/http-server subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `http_server_compute(x: i32, y: i32) -> i32` (alias `超文本服务计算`): computes the http-server metric.
- `http_server_verify(x: i32, y: i32, expected: i32) -> i32` (alias `超文本服务校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/cloud/http-server/li_cloud_http_server`
- `li pkg test libs/cloud/http-server/li_cloud_http_server`
- `li pkg build libs/cloud/http-server/li_cloud_http_server` (after signing the lockfile)
