# li_security_auth

- Category: `security`
- Subcategory: `auth`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the security/auth subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `auth_compute(x: i32, y: i32) -> i32` (alias `认证计算`): computes the auth metric.
- `auth_verify(x: i32, y: i32, expected: i32) -> i32` (alias `认证校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/security/auth/li_security_auth`
- `li pkg test libs/security/auth/li_security_auth`
- `li pkg build libs/security/auth/li_security_auth` (after signing the lockfile)
