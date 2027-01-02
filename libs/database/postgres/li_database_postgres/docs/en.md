# li_database_postgres

- Category: `database`
- Subcategory: `postgres`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the database/postgres subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `postgres_compute(x: i32, y: i32) -> i32` (alias `关系数据库计算`): computes the postgres metric.
- `postgres_verify(x: i32, y: i32, expected: i32) -> i32` (alias `关系数据库校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/database/postgres/li_database_postgres`
- `li pkg test libs/database/postgres/li_database_postgres`
- `li pkg build libs/database/postgres/li_database_postgres` (after signing the lockfile)
