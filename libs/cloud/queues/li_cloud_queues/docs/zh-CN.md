# li_cloud_queues

- 总分类：`cloud`（云）
- 子分类：`queues`（队列）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 云/队列 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `queues_compute(x: i32, y: i32) -> i32`（别名 `队列计算`）：计算 队列 指标。
- `queues_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `队列校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/cloud/queues/li_cloud_queues`
- `li pkg test libs/cloud/queues/li_cloud_queues`
- `li pkg build libs/cloud/queues/li_cloud_queues`（在完成锁文件签名后）
