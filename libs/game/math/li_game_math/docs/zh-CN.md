# li_game_math

- 总分类：`game`（游戏）
- 子分类：`math`（数学）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 游戏/数学 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `math_compute(x: i32, y: i32) -> i32`（别名 `数学计算`）：计算 数学 指标。
- `math_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `数学校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/game/math/li_game_math`
- `li pkg test libs/game/math/li_game_math`
- `li pkg build libs/game/math/li_game_math`（在完成锁文件签名后）
