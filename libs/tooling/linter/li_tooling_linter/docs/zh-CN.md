# li_tooling_linter

- 总分类：`tooling`（工具）
- 子分类：`linter`（静态检查器）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 工具/静态检查器 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `linter_compute(x: i32, y: i32) -> i32`（别名 `静态检查器计算`）：计算 静态检查器 指标。
- `linter_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `静态检查器校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/tooling/linter/li_tooling_linter`
- `li pkg test libs/tooling/linter/li_tooling_linter`
- `li pkg build libs/tooling/linter/li_tooling_linter`（在完成锁文件签名后）
