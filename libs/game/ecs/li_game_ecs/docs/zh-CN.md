# li_game_ecs

- 总分类：`game`（游戏）
- 子分类：`ecs`（实体组件）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 游戏/实体组件 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `ecs_compute(x: i32, y: i32) -> i32`（别名 `实体组件计算`）：计算 实体组件 指标。
- `ecs_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `实体组件校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/game/ecs/li_game_ecs`
- `li pkg test libs/game/ecs/li_game_ecs`
- `li pkg build libs/game/ecs/li_game_ecs`（在完成锁文件签名后）
