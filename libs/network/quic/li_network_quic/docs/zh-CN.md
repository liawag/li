# li_network_quic

- 总分类：`network`（网络）
- 子分类：`quic`（快速传输）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 网络/快速传输 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `quic_compute(x: i32, y: i32) -> i32`（别名 `快速传输计算`）：计算 快速传输 指标。
- `quic_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `快速传输校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/network/quic/li_network_quic`
- `li pkg test libs/network/quic/li_network_quic`
- `li pkg build libs/network/quic/li_network_quic`（在完成锁文件签名后）
