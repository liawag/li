# li_database_redis

- Category: `database`
- Subcategory: `redis`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the database/redis subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `redis_compute(x: i32, y: i32) -> i32` (alias `键值存储计算`): computes the redis metric.
- `redis_verify(x: i32, y: i32, expected: i32) -> i32` (alias `键值存储校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/database/redis/li_database_redis`
- `li pkg test libs/database/redis/li_database_redis`
- `li pkg build libs/database/redis/li_database_redis` (after signing the lockfile)
