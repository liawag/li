# li_gui_layout

- 总分类：`gui`（界面）
- 子分类：`layout`（布局）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 界面/布局 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `layout_compute(x: i32, y: i32) -> i32`（别名 `布局计算`）：计算 布局 指标。
- `layout_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `布局校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/gui/layout/li_gui_layout`
- `li pkg test libs/gui/layout/li_gui_layout`
- `li pkg build libs/gui/layout/li_gui_layout`（在完成锁文件签名后）
