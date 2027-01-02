# li_security_crypto

- 总分类：`security`（安全）
- 子分类：`crypto`（密码学）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 安全/密码学 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `crypto_compute(x: i32, y: i32) -> i32`（别名 `密码学计算`）：计算 密码学 指标。
- `crypto_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `密码学校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/security/crypto/li_security_crypto`
- `li pkg test libs/security/crypto/li_security_crypto`
- `li pkg build libs/security/crypto/li_security_crypto`（在完成锁文件签名后）
