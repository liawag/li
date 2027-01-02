# li_security_secrets

- Category: `security`
- Subcategory: `secrets`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the security/secrets subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `secrets_compute(x: i32, y: i32) -> i32` (alias `密钥管理计算`): computes the secrets metric.
- `secrets_verify(x: i32, y: i32, expected: i32) -> i32` (alias `密钥管理校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/security/secrets/li_security_secrets`
- `li pkg test libs/security/secrets/li_security_secrets`
- `li pkg build libs/security/secrets/li_security_secrets` (after signing the lockfile)
