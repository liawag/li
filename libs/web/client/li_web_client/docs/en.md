# li_web_client

- Category: `web`
- Subcategory: `client`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the web/client subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `client_compute(x: i32, y: i32) -> i32` (alias `客户端计算`): computes the client metric.
- `client_verify(x: i32, y: i32, expected: i32) -> i32` (alias `客户端校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/web/client/li_web_client`
- `li pkg test libs/web/client/li_web_client`
- `li pkg build libs/web/client/li_web_client` (after signing the lockfile)
