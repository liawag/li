# li_science_geospatial

- Category: `science`
- Subcategory: `geospatial`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the science/geospatial subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `geospatial_compute(x: i32, y: i32) -> i32` (alias `地理空间计算`): computes the geospatial metric.
- `geospatial_verify(x: i32, y: i32, expected: i32) -> i32` (alias `地理空间校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/science/geospatial/li_science_geospatial`
- `li pkg test libs/science/geospatial/li_science_geospatial`
- `li pkg build libs/science/geospatial/li_science_geospatial` (after signing the lockfile)
