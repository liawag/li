# li_concurrency_atomics

- 总分类：`concurrency`（并发）
- 子分类：`atomics`（原子操作）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 并发/原子操作 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `atomics_compute(x: i32, y: i32) -> i32`（别名 `原子操作计算`）：计算 原子操作 指标。
- `atomics_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `原子操作校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/concurrency/atomics/li_concurrency_atomics`
- `li pkg test libs/concurrency/atomics/li_concurrency_atomics`
- `li pkg build libs/concurrency/atomics/li_concurrency_atomics`（在完成锁文件签名后）
