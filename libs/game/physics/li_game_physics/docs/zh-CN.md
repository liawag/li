# li_game_physics

- 总分类：`game`（游戏）
- 子分类：`physics`（物理）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 游戏/物理 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `physics_compute(x: i32, y: i32) -> i32`（别名 `物理计算`）：计算 物理 指标。
- `physics_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `物理校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/game/physics/li_game_physics`
- `li pkg test libs/game/physics/li_game_physics`
- `li pkg build libs/game/physics/li_game_physics`（在完成锁文件签名后）
