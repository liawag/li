# li_network_dns

- Category: `network`
- Subcategory: `dns`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the network/dns subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `dns_compute(x: i32, y: i32) -> i32` (alias `域名解析计算`): computes the dns metric.
- `dns_verify(x: i32, y: i32, expected: i32) -> i32` (alias `域名解析校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/network/dns/li_network_dns`
- `li pkg test libs/network/dns/li_network_dns`
- `li pkg build libs/network/dns/li_network_dns` (after signing the lockfile)
