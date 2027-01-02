# li_database_mysql

- 总分类：`database`（数据库）
- 子分类：`mysql`（网络数据库）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 数据库/网络数据库 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `mysql_compute(x: i32, y: i32) -> i32`（别名 `网络数据库计算`）：计算 网络数据库 指标。
- `mysql_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `网络数据库校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/database/mysql/li_database_mysql`
- `li pkg test libs/database/mysql/li_database_mysql`
- `li pkg build libs/database/mysql/li_database_mysql`（在完成锁文件签名后）
