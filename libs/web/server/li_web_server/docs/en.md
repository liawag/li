# li_web_server

- Category: `web`
- Subcategory: `server`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the web/server subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `server_compute(x: i32, y: i32) -> i32` (alias `服务端计算`): computes the server metric.
- `server_verify(x: i32, y: i32, expected: i32) -> i32` (alias `服务端校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/web/server/li_web_server`
- `li pkg test libs/web/server/li_web_server`
- `li pkg build libs/web/server/li_web_server` (after signing the lockfile)
