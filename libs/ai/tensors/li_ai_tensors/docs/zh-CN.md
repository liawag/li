# li_ai_tensors

- 总分类：`ai`（智能）
- 子分类：`tensors`（张量）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 智能/张量 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `tensors_compute(x: i32, y: i32) -> i32`（别名 `张量计算`）：计算 张量 指标。
- `tensors_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `张量校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/ai/tensors/li_ai_tensors`
- `li pkg test libs/ai/tensors/li_ai_tensors`
- `li pkg build libs/ai/tensors/li_ai_tensors`（在完成锁文件签名后）
