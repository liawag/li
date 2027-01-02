# li_database_orm

- Category: `database`
- Subcategory: `orm`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the database/orm subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `orm_compute(x: i32, y: i32) -> i32` (alias `对象映射计算`): computes the orm metric.
- `orm_verify(x: i32, y: i32, expected: i32) -> i32` (alias `对象映射校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/database/orm/li_database_orm`
- `li pkg test libs/database/orm/li_database_orm`
- `li pkg build libs/database/orm/li_database_orm` (after signing the lockfile)
