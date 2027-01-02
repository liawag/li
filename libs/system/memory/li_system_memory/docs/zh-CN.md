# li_system_memory

- 总分类：`system`（系统）
- 子分类：`memory`（内存）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 系统/内存 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `memory_compute(x: i32, y: i32) -> i32`（别名 `内存计算`）：计算 内存 指标。
- `memory_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `内存校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/system/memory/li_system_memory`
- `li pkg test libs/system/memory/li_system_memory`
- `li pkg build libs/system/memory/li_system_memory`（在完成锁文件签名后）
