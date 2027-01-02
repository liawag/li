# li_text_template

- 总分类：`text`（文本）
- 子分类：`template`（模板）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 文本/模板 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `template_compute(x: i32, y: i32) -> i32`（别名 `模板计算`）：计算 模板 指标。
- `template_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `模板校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/text/template/li_text_template`
- `li pkg test libs/text/template/li_text_template`
- `li pkg build libs/text/template/li_text_template`（在完成锁文件签名后）
