# li_game_asset

- 总分类：`game`（游戏）
- 子分类：`asset`（资源）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 游戏/资源 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `asset_compute(x: i32, y: i32) -> i32`（别名 `资源计算`）：计算 资源 指标。
- `asset_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `资源校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/game/asset/li_game_asset`
- `li pkg test libs/game/asset/li_game_asset`
- `li pkg build libs/game/asset/li_game_asset`（在完成锁文件签名后）
