# li_system_os_info

- 总分类：`system`（系统）
- 子分类：`os-info`（系统信息）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 系统/系统信息 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `os_info_compute(x: i32, y: i32) -> i32`（别名 `系统信息计算`）：计算 系统信息 指标。
- `os_info_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `系统信息校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/system/os-info/li_system_os_info`
- `li pkg test libs/system/os-info/li_system_os_info`
- `li pkg build libs/system/os-info/li_system_os_info`（在完成锁文件签名后）
