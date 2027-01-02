# li_network_sockets

- Category: `network`
- Subcategory: `sockets`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the network/sockets subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `sockets_compute(x: i32, y: i32) -> i32` (alias `套接字计算`): computes the sockets metric.
- `sockets_verify(x: i32, y: i32, expected: i32) -> i32` (alias `套接字校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/network/sockets/li_network_sockets`
- `li pkg test libs/network/sockets/li_network_sockets`
- `li pkg build libs/network/sockets/li_network_sockets` (after signing the lockfile)
