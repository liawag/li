# li_database_mysql

- Category: `database`
- Subcategory: `mysql`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the database/mysql subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `mysql_compute(x: i32, y: i32) -> i32` (alias `网络数据库计算`): computes the mysql metric.
- `mysql_verify(x: i32, y: i32, expected: i32) -> i32` (alias `网络数据库校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/database/mysql/li_database_mysql`
- `li pkg test libs/database/mysql/li_database_mysql`
- `li pkg build libs/database/mysql/li_database_mysql` (after signing the lockfile)
