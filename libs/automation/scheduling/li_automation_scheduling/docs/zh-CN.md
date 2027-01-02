# li_automation_scheduling

- 总分类：`automation`（自动化）
- 子分类：`scheduling`（调度）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 自动化/调度 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `scheduling_compute(x: i32, y: i32) -> i32`（别名 `调度计算`）：计算 调度 指标。
- `scheduling_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `调度校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/automation/scheduling/li_automation_scheduling`
- `li pkg test libs/automation/scheduling/li_automation_scheduling`
- `li pkg build libs/automation/scheduling/li_automation_scheduling`（在完成锁文件签名后）
