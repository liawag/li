# li_concurrency_threads

- Category: `concurrency`
- Subcategory: `threads`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the concurrency/threads subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `threads_compute(x: i32, y: i32) -> i32` (alias `线程计算`): computes the threads metric.
- `threads_verify(x: i32, y: i32, expected: i32) -> i32` (alias `线程校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/concurrency/threads/li_concurrency_threads`
- `li pkg test libs/concurrency/threads/li_concurrency_threads`
- `li pkg build libs/concurrency/threads/li_concurrency_threads` (after signing the lockfile)
