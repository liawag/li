# li_data_serialization

- Category: `data`
- Subcategory: `serialization`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the data/serialization subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `serialization_compute(x: i32, y: i32) -> i32` (alias `序列化计算`): computes the serialization metric.
- `serialization_verify(x: i32, y: i32, expected: i32) -> i32` (alias `序列化校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/data/serialization/li_data_serialization`
- `li pkg test libs/data/serialization/li_data_serialization`
- `li pkg build libs/data/serialization/li_data_serialization` (after signing the lockfile)
