# li_network_http

- Category: `network`
- Subcategory: `http`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the network/http subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `http_compute(x: i32, y: i32) -> i32` (alias `超文本协议计算`): computes the http metric.
- `http_verify(x: i32, y: i32, expected: i32) -> i32` (alias `超文本协议校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/network/http/li_network_http`
- `li pkg test libs/network/http/li_network_http`
- `li pkg build libs/network/http/li_network_http` (after signing the lockfile)
