# li_system_process

- 总分类：`system`（系统）
- 子分类：`process`（进程）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 系统/进程 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `process_compute(x: i32, y: i32) -> i32`（别名 `进程计算`）：计算 进程 指标。
- `process_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `进程校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/system/process/li_system_process`
- `li pkg test libs/system/process/li_system_process`
- `li pkg build libs/system/process/li_system_process`（在完成锁文件签名后）
