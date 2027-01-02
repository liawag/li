# li_media_codecs

- Category: `media`
- Subcategory: `codecs`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the media/codecs subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `codecs_compute(x: i32, y: i32) -> i32` (alias `编解码计算`): computes the codecs metric.
- `codecs_verify(x: i32, y: i32, expected: i32) -> i32` (alias `编解码校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/media/codecs/li_media_codecs`
- `li pkg test libs/media/codecs/li_media_codecs`
- `li pkg build libs/media/codecs/li_media_codecs` (after signing the lockfile)
