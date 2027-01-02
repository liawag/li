# li_cloud_observability

- 总分类：`cloud`（云）
- 子分类：`observability`（可观测）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 云/可观测 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `observability_compute(x: i32, y: i32) -> i32`（别名 `可观测计算`）：计算 可观测 指标。
- `observability_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `可观测校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/cloud/observability/li_cloud_observability`
- `li pkg test libs/cloud/observability/li_cloud_observability`
- `li pkg build libs/cloud/observability/li_cloud_observability`（在完成锁文件签名后）
