# li_web_middleware

- Category: `web`
- Subcategory: `middleware`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the web/middleware subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `middleware_compute(x: i32, y: i32) -> i32` (alias `中间件计算`): computes the middleware metric.
- `middleware_verify(x: i32, y: i32, expected: i32) -> i32` (alias `中间件校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/web/middleware/li_web_middleware`
- `li pkg test libs/web/middleware/li_web_middleware`
- `li pkg build libs/web/middleware/li_web_middleware` (after signing the lockfile)
