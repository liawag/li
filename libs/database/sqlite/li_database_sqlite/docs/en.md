# li_database_sqlite

- Category: `database`
- Subcategory: `sqlite`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the database/sqlite subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `sqlite_compute(x: i32, y: i32) -> i32` (alias `嵌入式数据库计算`): computes the sqlite metric.
- `sqlite_verify(x: i32, y: i32, expected: i32) -> i32` (alias `嵌入式数据库校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/database/sqlite/li_database_sqlite`
- `li pkg test libs/database/sqlite/li_database_sqlite`
- `li pkg build libs/database/sqlite/li_database_sqlite` (after signing the lockfile)
