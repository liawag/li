# li_system_memory

- Category: `system`
- Subcategory: `memory`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the system/memory subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `memory_compute(x: i32, y: i32) -> i32` (alias `内存计算`): computes the memory metric.
- `memory_verify(x: i32, y: i32, expected: i32) -> i32` (alias `内存校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/system/memory/li_system_memory`
- `li pkg test libs/system/memory/li_system_memory`
- `li pkg build libs/system/memory/li_system_memory` (after signing the lockfile)
