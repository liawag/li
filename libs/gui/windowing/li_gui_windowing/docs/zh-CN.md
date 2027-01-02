# li_gui_windowing

- 总分类：`gui`（界面）
- 子分类：`windowing`（窗口）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 界面/窗口 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `windowing_compute(x: i32, y: i32) -> i32`（别名 `窗口计算`）：计算 窗口 指标。
- `windowing_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `窗口校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/gui/windowing/li_gui_windowing`
- `li pkg test libs/gui/windowing/li_gui_windowing`
- `li pkg build libs/gui/windowing/li_gui_windowing`（在完成锁文件签名后）
