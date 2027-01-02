# li_data_binary_codecs

- Category: `data`
- Subcategory: `binary-codecs`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the data/binary-codecs subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `binary_codecs_compute(x: i32, y: i32) -> i32` (alias `二进制编解码计算`): computes the binary-codecs metric.
- `binary_codecs_verify(x: i32, y: i32, expected: i32) -> i32` (alias `二进制编解码校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/data/binary-codecs/li_data_binary_codecs`
- `li pkg test libs/data/binary-codecs/li_data_binary_codecs`
- `li pkg build libs/data/binary-codecs/li_data_binary_codecs` (after signing the lockfile)
