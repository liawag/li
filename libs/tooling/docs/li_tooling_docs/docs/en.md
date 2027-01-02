# li_tooling_docs

- Category: `tooling`
- Subcategory: `docs`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the tooling/docs subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `docs_compute(x: i32, y: i32) -> i32` (alias `文档计算`): computes the docs metric.
- `docs_verify(x: i32, y: i32, expected: i32) -> i32` (alias `文档校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/tooling/docs/li_tooling_docs`
- `li pkg test libs/tooling/docs/li_tooling_docs`
- `li pkg build libs/tooling/docs/li_tooling_docs` (after signing the lockfile)
