# li_text_formatting

- 总分类：`text`（文本）
- 子分类：`formatting`（格式化）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 文本/格式化 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `formatting_compute(x: i32, y: i32) -> i32`（别名 `格式化计算`）：计算 格式化 指标。
- `formatting_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `格式化校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/text/formatting/li_text_formatting`
- `li pkg test libs/text/formatting/li_text_formatting`
- `li pkg build libs/text/formatting/li_text_formatting`（在完成锁文件签名后）
