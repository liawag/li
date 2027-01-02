# li_compute_numeric

- 总分类：`compute`（计算）
- 子分类：`numeric`（数值计算）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 计算/数值计算 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `numeric_compute(x: i32, y: i32) -> i32`（别名 `数值计算计算`）：计算 数值计算 指标。
- `numeric_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `数值计算校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/compute/numeric/li_compute_numeric`
- `li pkg test libs/compute/numeric/li_compute_numeric`
- `li pkg build libs/compute/numeric/li_compute_numeric`（在完成锁文件签名后）
