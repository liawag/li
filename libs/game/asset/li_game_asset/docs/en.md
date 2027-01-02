# li_game_asset

- Category: `game`
- Subcategory: `asset`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the game/asset subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `asset_compute(x: i32, y: i32) -> i32` (alias `资源计算`): computes the asset metric.
- `asset_verify(x: i32, y: i32, expected: i32) -> i32` (alias `资源校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/game/asset/li_game_asset`
- `li pkg test libs/game/asset/li_game_asset`
- `li pkg build libs/game/asset/li_game_asset` (after signing the lockfile)
