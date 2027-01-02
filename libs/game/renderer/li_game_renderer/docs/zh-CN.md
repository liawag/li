# li_game_renderer

- 总分类：`game`（游戏）
- 子分类：`renderer`（渲染器）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 游戏/渲染器 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `renderer_compute(x: i32, y: i32) -> i32`（别名 `渲染器计算`）：计算 渲染器 指标。
- `renderer_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `渲染器校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/game/renderer/li_game_renderer`
- `li pkg test libs/game/renderer/li_game_renderer`
- `li pkg build libs/game/renderer/li_game_renderer`（在完成锁文件签名后）
