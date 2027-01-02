# li_database_migrations

- Category: `database`
- Subcategory: `migrations`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the database/migrations subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `migrations_compute(x: i32, y: i32) -> i32` (alias `数据迁移计算`): computes the migrations metric.
- `migrations_verify(x: i32, y: i32, expected: i32) -> i32` (alias `数据迁移校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/database/migrations/li_database_migrations`
- `li pkg test libs/database/migrations/li_database_migrations`
- `li pkg build libs/database/migrations/li_database_migrations` (after signing the lockfile)
