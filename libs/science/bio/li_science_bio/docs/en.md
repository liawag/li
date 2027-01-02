# li_science_bio

- Category: `science`
- Subcategory: `bio`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the science/bio subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `bio_compute(x: i32, y: i32) -> i32` (alias `生物计算`): computes the bio metric.
- `bio_verify(x: i32, y: i32, expected: i32) -> i32` (alias `生物校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/science/bio/li_science_bio`
- `li pkg test libs/science/bio/li_science_bio`
- `li pkg build libs/science/bio/li_science_bio` (after signing the lockfile)
