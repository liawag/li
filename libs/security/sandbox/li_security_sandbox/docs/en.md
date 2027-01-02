# li_security_sandbox

- Category: `security`
- Subcategory: `sandbox`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the security/sandbox subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `sandbox_compute(x: i32, y: i32) -> i32` (alias `沙箱计算`): computes the sandbox metric.
- `sandbox_verify(x: i32, y: i32, expected: i32) -> i32` (alias `沙箱校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/security/sandbox/li_security_sandbox`
- `li pkg test libs/security/sandbox/li_security_sandbox`
- `li pkg build libs/security/sandbox/li_security_sandbox` (after signing the lockfile)
