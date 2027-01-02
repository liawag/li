# li_tooling_build

- 总分类：`tooling`（工具）
- 子分类：`build`（构建）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 工具/构建 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `build_compute(x: i32, y: i32) -> i32`（别名 `构建计算`）：计算 构建 指标。
- `build_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `构建校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/tooling/build/li_tooling_build`
- `li pkg test libs/tooling/build/li_tooling_build`
- `li pkg build libs/tooling/build/li_tooling_build`（在完成锁文件签名后）
