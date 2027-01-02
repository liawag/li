# li_game_renderer

- Category: `game`
- Subcategory: `renderer`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the game/renderer subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `renderer_compute(x: i32, y: i32) -> i32` (alias `渲染器计算`): computes the renderer metric.
- `renderer_verify(x: i32, y: i32, expected: i32) -> i32` (alias `渲染器校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/game/renderer/li_game_renderer`
- `li pkg test libs/game/renderer/li_game_renderer`
- `li pkg build libs/game/renderer/li_game_renderer` (after signing the lockfile)
