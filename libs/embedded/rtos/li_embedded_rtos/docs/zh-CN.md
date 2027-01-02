# li_embedded_rtos

- 总分类：`embedded`（嵌入式）
- 子分类：`rtos`（实时系统）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 嵌入式/实时系统 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `rtos_compute(x: i32, y: i32) -> i32`（别名 `实时系统计算`）：计算 实时系统 指标。
- `rtos_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `实时系统校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/embedded/rtos/li_embedded_rtos`
- `li pkg test libs/embedded/rtos/li_embedded_rtos`
- `li pkg build libs/embedded/rtos/li_embedded_rtos`（在完成锁文件签名后）
