# li_data_xml

- 总分类：`data`（数据）
- 子分类：`xml`（标记文本）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 数据/标记文本 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `xml_compute(x: i32, y: i32) -> i32`（别名 `标记文本计算`）：计算 标记文本 指标。
- `xml_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `标记文本校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/data/xml/li_data_xml`
- `li pkg test libs/data/xml/li_data_xml`
- `li pkg build libs/data/xml/li_data_xml`（在完成锁文件签名后）
