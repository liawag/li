# li_tooling_package_manager

- 总分类：`tooling`（工具）
- 子分类：`package-manager`（包管理）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 工具/包管理 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `package_manager_compute(x: i32, y: i32) -> i32`（别名 `包管理计算`）：计算 包管理 指标。
- `package_manager_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `包管理校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/tooling/package-manager/li_tooling_package_manager`
- `li pkg test libs/tooling/package-manager/li_tooling_package_manager`
- `li pkg build libs/tooling/package-manager/li_tooling_package_manager`（在完成锁文件签名后）
