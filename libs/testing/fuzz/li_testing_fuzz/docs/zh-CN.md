# li_testing_fuzz

- 总分类：`testing`（测试）
- 子分类：`fuzz`（模糊测试）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 测试/模糊测试 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `fuzz_compute(x: i32, y: i32) -> i32`（别名 `模糊测试计算`）：计算 模糊测试 指标。
- `fuzz_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `模糊测试校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/testing/fuzz/li_testing_fuzz`
- `li pkg test libs/testing/fuzz/li_testing_fuzz`
- `li pkg build libs/testing/fuzz/li_testing_fuzz`（在完成锁文件签名后）
