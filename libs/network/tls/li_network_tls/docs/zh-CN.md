# li_network_tls

- 总分类：`network`（网络）
- 子分类：`tls`（传输安全）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 网络/传输安全 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `tls_compute(x: i32, y: i32) -> i32`（别名 `传输安全计算`）：计算 传输安全 指标。
- `tls_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `传输安全校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/network/tls/li_network_tls`
- `li pkg test libs/network/tls/li_network_tls`
- `li pkg build libs/network/tls/li_network_tls`（在完成锁文件签名后）
