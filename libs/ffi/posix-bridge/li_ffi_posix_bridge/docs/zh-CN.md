# li_ffi_posix_bridge

- 总分类：`ffi`（跨语言）
- 子分类：`posix-bridge`（系统接口桥接）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 跨语言/系统接口桥接 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `posix_bridge_compute(x: i32, y: i32) -> i32`（别名 `系统接口桥接计算`）：计算 系统接口桥接 指标。
- `posix_bridge_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `系统接口桥接校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/ffi/posix-bridge/li_ffi_posix_bridge`
- `li pkg test libs/ffi/posix-bridge/li_ffi_posix_bridge`
- `li pkg build libs/ffi/posix-bridge/li_ffi_posix_bridge`（在完成锁文件签名后）
