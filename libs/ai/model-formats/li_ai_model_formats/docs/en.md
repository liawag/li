# li_ai_model_formats

- Category: `ai`
- Subcategory: `model-formats`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the ai/model-formats subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `model_formats_compute(x: i32, y: i32) -> i32` (alias `模型格式计算`): computes the model-formats metric.
- `model_formats_verify(x: i32, y: i32, expected: i32) -> i32` (alias `模型格式校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/ai/model-formats/li_ai_model_formats`
- `li pkg test libs/ai/model-formats/li_ai_model_formats`
- `li pkg build libs/ai/model-formats/li_ai_model_formats` (after signing the lockfile)
