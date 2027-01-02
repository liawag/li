# li_security_x509

- Category: `security`
- Subcategory: `x509`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the security/x509 subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `x509_compute(x: i32, y: i32) -> i32` (alias `证书计算`): computes the x509 metric.
- `x509_verify(x: i32, y: i32, expected: i32) -> i32` (alias `证书校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/security/x509/li_security_x509`
- `li pkg test libs/security/x509/li_security_x509`
- `li pkg build libs/security/x509/li_security_x509` (after signing the lockfile)
