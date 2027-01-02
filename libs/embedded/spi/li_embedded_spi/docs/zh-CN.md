# li_embedded_spi

- 总分类：`embedded`（嵌入式）
- 子分类：`spi`（串行外设）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 嵌入式/串行外设 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `spi_compute(x: i32, y: i32) -> i32`（别名 `串行外设计算`）：计算 串行外设 指标。
- `spi_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `串行外设校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/embedded/spi/li_embedded_spi`
- `li pkg test libs/embedded/spi/li_embedded_spi`
- `li pkg build libs/embedded/spi/li_embedded_spi`（在完成锁文件签名后）
