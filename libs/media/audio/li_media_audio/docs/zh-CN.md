# li_media_audio

- 总分类：`media`（媒体）
- 子分类：`audio`（音频）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 媒体/音频 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `audio_compute(x: i32, y: i32) -> i32`（别名 `音频计算`）：计算 音频 指标。
- `audio_verify(x: i32, y: i32, expected: i32) -> i32`（别名 `音频校验`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/media/audio/li_media_audio`
- `li pkg test libs/media/audio/li_media_audio`
- `li pkg build libs/media/audio/li_media_audio`（在完成锁文件签名后）
