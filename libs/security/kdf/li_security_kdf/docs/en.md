# li_security_kdf

- Category: `security`
- Subcategory: `kdf`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the security/kdf subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `kdf_compute(x: i32, y: i32) -> i32` (alias `密钥派生计算`): computes the kdf metric.
- `kdf_verify(x: i32, y: i32, expected: i32) -> i32` (alias `密钥派生校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/security/kdf/li_security_kdf`
- `li pkg test libs/security/kdf/li_security_kdf`
- `li pkg build libs/security/kdf/li_security_kdf` (after signing the lockfile)
