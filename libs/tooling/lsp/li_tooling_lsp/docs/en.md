# li_tooling_lsp

- Category: `tooling`
- Subcategory: `lsp`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the tooling/lsp subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `lsp_compute(x: i32, y: i32) -> i32` (alias `语言服务计算`): computes the lsp metric.
- `lsp_verify(x: i32, y: i32, expected: i32) -> i32` (alias `语言服务校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/tooling/lsp/li_tooling_lsp`
- `li pkg test libs/tooling/lsp/li_tooling_lsp`
- `li pkg build libs/tooling/lsp/li_tooling_lsp` (after signing the lockfile)
