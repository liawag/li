# li_concurrency_async

- Category: `concurrency`
- Subcategory: `async`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the concurrency/async subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `async_compute(x: i32, y: i32) -> i32` (alias `异步计算`): computes the async metric.
- `async_verify(x: i32, y: i32, expected: i32) -> i32` (alias `异步校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/concurrency/async/li_concurrency_async`
- `li pkg test libs/concurrency/async/li_concurrency_async`
- `li pkg build libs/concurrency/async/li_concurrency_async` (after signing the lockfile)
