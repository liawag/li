# li_concurrency_channels

- 总分类：`concurrency`（并发）
- 子分类：`channels`（通道）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 并发/通道 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `channels_compute(x: i32, y: i32) -> i32`（别名 `通道计算`）：计算 通道 指标。
- `channels_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `通道校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/concurrency/channels/li_concurrency_channels`
- `li pkg test libs/concurrency/channels/li_concurrency_channels`
- `li pkg build libs/concurrency/channels/li_concurrency_channels`（在完成锁文件签名后）
