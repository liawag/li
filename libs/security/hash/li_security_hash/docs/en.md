# li_security_hash

- Category: `security`
- Subcategory: `hash`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the security/hash subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `hash_compute(x: i32, y: i32) -> i32` (alias `哈希计算`): computes the hash metric.
- `hash_verify(x: i32, y: i32, expected: i32) -> i32` (alias `哈希校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/security/hash/li_security_hash`
- `li pkg test libs/security/hash/li_security_hash`
- `li pkg build libs/security/hash/li_security_hash` (after signing the lockfile)
