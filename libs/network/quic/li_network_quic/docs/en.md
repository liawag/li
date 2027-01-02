# li_network_quic

- Category: `network`
- Subcategory: `quic`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the network/quic subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `quic_compute(x: i32, y: i32) -> i32` (alias `快速传输计算`): computes the quic metric.
- `quic_verify(x: i32, y: i32, expected: i32) -> i32` (alias `快速传输校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/network/quic/li_network_quic`
- `li pkg test libs/network/quic/li_network_quic`
- `li pkg build libs/network/quic/li_network_quic` (after signing the lockfile)
