# li_gui_rendering

- 总分类：`gui`（界面）
- 子分类：`rendering`（渲染）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 界面/渲染 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `rendering_compute(x: i32, y: i32) -> i32`（别名 `渲染计算`）：计算 渲染 指标。
- `rendering_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `渲染校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/gui/rendering/li_gui_rendering`
- `li pkg test libs/gui/rendering/li_gui_rendering`
- `li pkg build libs/gui/rendering/li_gui_rendering`（在完成锁文件签名后）
