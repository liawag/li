# li_game_input

- Category: `game`
- Subcategory: `input`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the game/input subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `input_compute(x: i32, y: i32) -> i32` (alias `输入计算`): computes the input metric.
- `input_verify(x: i32, y: i32, expected: i32) -> i32` (alias `输入校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/game/input/li_game_input`
- `li pkg test libs/game/input/li_game_input`
- `li pkg build libs/game/input/li_game_input` (after signing the lockfile)
