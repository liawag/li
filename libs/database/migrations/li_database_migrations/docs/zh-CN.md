# li_database_migrations

- 总分类：`database`（数据库）
- 子分类：`migrations`（数据迁移）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 数据库/数据迁移 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `migrations_compute(x: i32, y: i32) -> i32`（别名 `数据迁移计算`）：计算 数据迁移 指标。
- `migrations_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `数据迁移校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/database/migrations/li_database_migrations`
- `li pkg test libs/database/migrations/li_database_migrations`
- `li pkg build libs/database/migrations/li_database_migrations`（在完成锁文件签名后）
