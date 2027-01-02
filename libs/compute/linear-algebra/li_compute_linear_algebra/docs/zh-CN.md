# li_compute_linear_algebra

- 总分类：`compute`（计算）
- 子分类：`linear-algebra`（线性代数）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 计算/线性代数 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `linear_algebra_compute(x: i32, y: i32) -> i32`（别名 `线性代数计算`）：计算 线性代数 指标。
- `linear_algebra_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `线性代数校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/compute/linear-algebra/li_compute_linear_algebra`
- `li pkg test libs/compute/linear-algebra/li_compute_linear_algebra`
- `li pkg build libs/compute/linear-algebra/li_compute_linear_algebra`（在完成锁文件签名后）
