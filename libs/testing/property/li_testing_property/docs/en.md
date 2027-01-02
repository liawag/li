# li_testing_property

- Category: `testing`
- Subcategory: `property`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the testing/property subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `property_compute(x: i32, y: i32) -> i32` (alias `性质测试计算`): computes the property metric.
- `property_verify(x: i32, y: i32, expected: i32) -> i32` (alias `性质测试校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/testing/property/li_testing_property`
- `li pkg test libs/testing/property/li_testing_property`
- `li pkg build libs/testing/property/li_testing_property` (after signing the lockfile)
