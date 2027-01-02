# li_media_fonts

- Category: `media`
- Subcategory: `fonts`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the media/fonts subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `fonts_compute(x: i32, y: i32) -> i32` (alias `字体计算`): computes the fonts metric.
- `fonts_verify(x: i32, y: i32, expected: i32) -> i32` (alias `字体校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/media/fonts/li_media_fonts`
- `li pkg test libs/media/fonts/li_media_fonts`
- `li pkg build libs/media/fonts/li_media_fonts` (after signing the lockfile)
