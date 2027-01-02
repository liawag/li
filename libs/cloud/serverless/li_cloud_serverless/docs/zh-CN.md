# li_cloud_serverless

- 总分类：`cloud`（云）
- 子分类：`serverless`（无服务器）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 云/无服务器 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `serverless_compute(x: i32, y: i32) -> i32`（别名 `无服务器计算`）：计算 无服务器 指标。
- `serverless_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `无服务器校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/cloud/serverless/li_cloud_serverless`
- `li pkg test libs/cloud/serverless/li_cloud_serverless`
- `li pkg build libs/cloud/serverless/li_cloud_serverless`（在完成锁文件签名后）
