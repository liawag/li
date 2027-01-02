# li_network_tls

- Category: `network`
- Subcategory: `tls`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the network/tls subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `tls_compute(x: i32, y: i32) -> i32` (alias `传输安全计算`): computes the tls metric.
- `tls_verify(x: i32, y: i32, expected: i32) -> i32` (alias `传输安全校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/network/tls/li_network_tls`
- `li pkg test libs/network/tls/li_network_tls`
- `li pkg build libs/network/tls/li_network_tls` (after signing the lockfile)
