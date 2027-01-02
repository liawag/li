# li_media_video

- Category: `media`
- Subcategory: `video`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the media/video subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `video_compute(x: i32, y: i32) -> i32` (alias `视频计算`): computes the video metric.
- `video_verify(x: i32, y: i32, expected: i32) -> i32` (alias `视频校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/media/video/li_media_video`
- `li pkg test libs/media/video/li_media_video`
- `li pkg build libs/media/video/li_media_video` (after signing the lockfile)
