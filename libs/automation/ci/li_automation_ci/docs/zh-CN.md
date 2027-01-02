# li_automation_ci

- 总分类：`automation`（自动化）
- 子分类：`ci`（持续集成）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 自动化/持续集成 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `ci_compute(x: i32, y: i32) -> i32`（别名 `持续集成计算`）：计算 持续集成 指标。
- `ci_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `持续集成校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/automation/ci/li_automation_ci`
- `li pkg test libs/automation/ci/li_automation_ci`
- `li pkg build libs/automation/ci/li_automation_ci`（在完成锁文件签名后）
