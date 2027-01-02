# li_game_ecs

- Category: `game`
- Subcategory: `ecs`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the game/ecs subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `ecs_compute(x: i32, y: i32) -> i32` (alias `实体组件计算`): computes the ecs metric.
- `ecs_verify(x: i32, y: i32, expected: i32) -> i32` (alias `实体组件校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/game/ecs/li_game_ecs`
- `li pkg test libs/game/ecs/li_game_ecs`
- `li pkg build libs/game/ecs/li_game_ecs` (after signing the lockfile)
