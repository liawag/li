# li_science_statistics

- 总分类：`science`（科学）
- 子分类：`statistics`（统计汇总）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 科学/统计汇总 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `statistics_compute(x: i32, y: i32) -> i32`（别名 `统计汇总计算`）：计算 统计汇总 指标。
- `statistics_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `统计汇总校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/science/statistics/li_science_statistics`
- `li pkg test libs/science/statistics/li_science_statistics`
- `li pkg build libs/science/statistics/li_science_statistics`（在完成锁文件签名后）
