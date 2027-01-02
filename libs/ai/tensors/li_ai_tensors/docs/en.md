# li_ai_tensors

- Category: `ai`
- Subcategory: `tensors`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the ai/tensors subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `tensors_compute(x: i32, y: i32) -> i32` (alias `张量计算`): computes the tensors metric.
- `tensors_verify(x: i32, y: i32, expected: i32) -> i32` (alias `张量校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/ai/tensors/li_ai_tensors`
- `li pkg test libs/ai/tensors/li_ai_tensors`
- `li pkg build libs/ai/tensors/li_ai_tensors` (after signing the lockfile)
