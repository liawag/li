# li_web_routing

- Category: `web`
- Subcategory: `routing`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the web/routing subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `routing_compute(x: i32, y: i32) -> i32` (alias `路由计算`): computes the routing metric.
- `routing_verify(x: i32, y: i32, expected: i32) -> i32` (alias `路由校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/web/routing/li_web_routing`
- `li pkg test libs/web/routing/li_web_routing`
- `li pkg build libs/web/routing/li_web_routing` (after signing the lockfile)
