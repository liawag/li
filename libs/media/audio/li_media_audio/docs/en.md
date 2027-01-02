# li_media_audio

- Category: `media`
- Subcategory: `audio`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the media/audio subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `audio_compute(x: i32, y: i32) -> i32` (alias `音频计算`): computes the audio metric.
- `audio_verify(x: i32, y: i32, expected: i32) -> i32` (alias `音频校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/media/audio/li_media_audio`
- `li pkg test libs/media/audio/li_media_audio`
- `li pkg build libs/media/audio/li_media_audio` (after signing the lockfile)
