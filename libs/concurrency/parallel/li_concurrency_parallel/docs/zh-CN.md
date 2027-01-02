# li_concurrency_parallel

- 总分类：`concurrency`（并发）
- 子分类：`parallel`（并行）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 并发/并行 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `parallel_compute(x: i32, y: i32) -> i32`（别名 `并行计算`）：计算 并行 指标。
- `parallel_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `并行校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/concurrency/parallel/li_concurrency_parallel`
- `li pkg test libs/concurrency/parallel/li_concurrency_parallel`
- `li pkg build libs/concurrency/parallel/li_concurrency_parallel`（在完成锁文件签名后）
