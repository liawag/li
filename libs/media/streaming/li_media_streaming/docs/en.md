# li_media_streaming

- Category: `media`
- Subcategory: `streaming`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the media/streaming subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `streaming_compute(x: i32, y: i32) -> i32` (alias `流媒体计算`): computes the streaming metric.
- `streaming_verify(x: i32, y: i32, expected: i32) -> i32` (alias `流媒体校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/media/streaming/li_media_streaming`
- `li pkg test libs/media/streaming/li_media_streaming`
- `li pkg build libs/media/streaming/li_media_streaming` (after signing the lockfile)
