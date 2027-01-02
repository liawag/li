# li_ai_autodiff

- Category: `ai`
- Subcategory: `autodiff`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the ai/autodiff subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `autodiff_compute(x: i32, y: i32) -> i32` (alias `自动微分计算`): computes the autodiff metric.
- `autodiff_verify(x: i32, y: i32, expected: i32) -> i32` (alias `自动微分校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/ai/autodiff/li_ai_autodiff`
- `li pkg test libs/ai/autodiff/li_ai_autodiff`
- `li pkg build libs/ai/autodiff/li_ai_autodiff` (after signing the lockfile)
