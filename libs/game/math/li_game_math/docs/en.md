# li_game_math

- Category: `game`
- Subcategory: `math`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the game/math subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `math_compute(x: i32, y: i32) -> i32` (alias `数学计算`): computes the math metric.
- `math_verify(x: i32, y: i32, expected: i32) -> i32` (alias `数学校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/game/math/li_game_math`
- `li pkg test libs/game/math/li_game_math`
- `li pkg build libs/game/math/li_game_math` (after signing the lockfile)
