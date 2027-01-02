# li_cloud_rpc

- 总分类：`cloud`（云）
- 子分类：`rpc`（远程调用）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 云/远程调用 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `rpc_compute(x: i32, y: i32) -> i32`（别名 `远程调用计算`）：计算 远程调用 指标。
- `rpc_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `远程调用校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/cloud/rpc/li_cloud_rpc`
- `li pkg test libs/cloud/rpc/li_cloud_rpc`
- `li pkg build libs/cloud/rpc/li_cloud_rpc`（在完成锁文件签名后）
