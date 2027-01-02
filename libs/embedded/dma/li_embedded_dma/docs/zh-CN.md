# li_embedded_dma

- 总分类：`embedded`（嵌入式）
- 子分类：`dma`（直接内存）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 嵌入式/直接内存 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `dma_compute(x: i32, y: i32) -> i32`（别名 `直接内存计算`）：计算 直接内存 指标。
- `dma_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `直接内存校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/embedded/dma/li_embedded_dma`
- `li pkg test libs/embedded/dma/li_embedded_dma`
- `li pkg build libs/embedded/dma/li_embedded_dma`（在完成锁文件签名后）
