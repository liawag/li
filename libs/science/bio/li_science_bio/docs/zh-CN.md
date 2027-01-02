# li_science_bio

- 总分类：`science`（科学）
- 子分类：`bio`（生物）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 科学/生物 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `bio_compute(x: i32, y: i32) -> i32`（别名 `生物计算`）：计算 生物 指标。
- `bio_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `生物校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/science/bio/li_science_bio`
- `li pkg test libs/science/bio/li_science_bio`
- `li pkg build libs/science/bio/li_science_bio`（在完成锁文件签名后）
