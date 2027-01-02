# li_security_crypto

- Category: `security`
- Subcategory: `crypto`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the security/crypto subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `crypto_compute(x: i32, y: i32) -> i32` (alias `密码学计算`): computes the crypto metric.
- `crypto_verify(x: i32, y: i32, expected: i32) -> i32` (alias `密码学校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/security/crypto/li_security_crypto`
- `li pkg test libs/security/crypto/li_security_crypto`
- `li pkg build libs/security/crypto/li_security_crypto` (after signing the lockfile)
