# li_ffi_dynamic_loading

- 总分类：`ffi`（跨语言）
- 子分类：`dynamic-loading`（动态加载）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 跨语言/动态加载 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `dynamic_loading_compute(x: i32, y: i32) -> i32`（别名 `动态加载计算`）：计算 动态加载 指标。
- `dynamic_loading_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `动态加载校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/ffi/dynamic-loading/li_ffi_dynamic_loading`
- `li pkg test libs/ffi/dynamic-loading/li_ffi_dynamic_loading`
- `li pkg build libs/ffi/dynamic-loading/li_ffi_dynamic_loading`（在完成锁文件签名后）
