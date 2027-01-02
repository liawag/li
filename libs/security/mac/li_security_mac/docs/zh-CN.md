# li_security_mac

- 总分类：`security`（安全）
- 子分类：`mac`（消息认证）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 安全/消息认证 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `mac_compute(x: i32, y: i32) -> i32`（别名 `消息认证计算`）：计算 消息认证 指标。
- `mac_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `消息认证校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/security/mac/li_security_mac`
- `li pkg test libs/security/mac/li_security_mac`
- `li pkg build libs/security/mac/li_security_mac`（在完成锁文件签名后）
