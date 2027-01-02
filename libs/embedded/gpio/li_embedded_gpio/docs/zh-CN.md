# li_embedded_gpio

- 总分类：`embedded`（嵌入式）
- 子分类：`gpio`（通用输入输出）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 嵌入式/通用输入输出 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `gpio_compute(x: i32, y: i32) -> i32`（别名 `通用输入输出计算`）：计算 通用输入输出 指标。
- `gpio_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `通用输入输出校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/embedded/gpio/li_embedded_gpio`
- `li pkg test libs/embedded/gpio/li_embedded_gpio`
- `li pkg build libs/embedded/gpio/li_embedded_gpio`（在完成锁文件签名后）
