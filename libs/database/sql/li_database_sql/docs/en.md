# li_database_sql

- Category: `database`
- Subcategory: `sql`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the database/sql subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `sql_compute(x: i32, y: i32) -> i32` (alias `查询语言计算`): computes the sql metric.
- `sql_verify(x: i32, y: i32, expected: i32) -> i32` (alias `查询语言校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/database/sql/li_database_sql`
- `li pkg test libs/database/sql/li_database_sql`
- `li pkg build libs/database/sql/li_database_sql` (after signing the lockfile)
