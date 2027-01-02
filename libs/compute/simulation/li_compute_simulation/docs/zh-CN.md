# li_compute_simulation

- 总分类：`compute`（计算）
- 子分类：`simulation`（仿真）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 计算/仿真 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `simulation_compute(x: i32, y: i32) -> i32`（别名 `仿真计算`）：计算 仿真 指标。
- `simulation_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `仿真校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/compute/simulation/li_compute_simulation`
- `li pkg test libs/compute/simulation/li_compute_simulation`
- `li pkg build libs/compute/simulation/li_compute_simulation`（在完成锁文件签名后）
