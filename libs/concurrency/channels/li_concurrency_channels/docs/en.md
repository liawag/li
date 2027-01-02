# li_concurrency_channels

- Category: `concurrency`
- Subcategory: `channels`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the concurrency/channels subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `channels_compute(x: i32, y: i32) -> i32` (alias `通道计算`): computes the channels metric.
- `channels_verify(x: i32, y: i32, expected: i32) -> i32` (alias `通道校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/concurrency/channels/li_concurrency_channels`
- `li pkg test libs/concurrency/channels/li_concurrency_channels`
- `li pkg build libs/concurrency/channels/li_concurrency_channels` (after signing the lockfile)
