# li_security_mac

- Category: `security`
- Subcategory: `mac`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the security/mac subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `mac_compute(x: i32, y: i32) -> i32` (alias `消息认证计算`): computes the mac metric.
- `mac_verify(x: i32, y: i32, expected: i32) -> i32` (alias `消息认证校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/security/mac/li_security_mac`
- `li pkg test libs/security/mac/li_security_mac`
- `li pkg build libs/security/mac/li_security_mac` (after signing the lockfile)
