---
title: 锁文件规范
document_id: LI-SPEC-MANIFEST-020
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: zh-CN
---

# 锁文件规范

## 1. 格式与角色

- 锁文件固定名为 `li.lock`，使用 TOML 1.0 子集，UTF-8、`LF` 换行；顶层仅允许 `lock-version`、`[[package]]`、`[[root]]` 与 `[metadata]`。
- `lock-version = 1`。锁文件**必须**由工具生成，不得手工编辑；编辑器/工具读取必须容忍字段顺序变化，但工具写出必须按下述顺序规范化。
- 锁文件记录：解析后的全部包（含传递依赖）的名称、版本、来源、内容校验和、启用的特性、依赖边、目标三元组与目标描述哈希、构建档位与影响语义的选项、权限摘要与签名者信息。
- 锁文件不包含时间戳、主机名、绝对路径、环境变量或网络元数据；相同输入的重新解析必须字节级一致。

## 2. 结构

```toml
lock-version = 1

[[root]]
name = "example"
version = "0.1.0"
target = "x86_64-unknown-linux-gnu"
target-desc-hash = "sha256:..."
profile = "release"
features = ["default", "std"]

[[package]]
name = "codec"
version = "1.2.3"
source = "index+https://example.invalid/index"
checksum = "sha256:..."        # 内容寻址摘要
features = ["simd"]
dependencies = ["math 0.4.1"]

[[package]]
name = "math"
version = "0.4.1"
source = "path+../math"
checksum = "sha256:..."

[metadata]
lock-signer = "li-dev"
```

- 排序：`[[root]]` 按 `name`、`version`、`target` 字节序；`[[package]]` 按 `name`、`version`、`source` 字节序；`dependencies` 与 `features` 按字节序升序。
- `source` 形式：`index+<url>`（内容寻址索引）、`git+<url>?rev=<commit>`、`path+<相对路径>`（路径相对包根且不含 `..` 逃逸）；`checksum` 为内容摘要，路径依赖也**必须**有校验和（防止静默变更，M9 起强制）。
- `[[root]]` 记录每个构建目标的解析结果；同一锁文件可含多个 root（工作区成员/多个目标）。`target-desc-hash` 与目标特性集合保证跨目标可复现。
- 依赖边 `dependencies` 采用 `<name> <version>`（同包名多版本时必须带版本）；可选依赖仅在启用时出现，并列在 `features` 中。

## 3. 更新与验证

- `li` 在构建时**必须**验证：锁文件与清单一致、所有校验和匹配、签名者有效（默认开启签名验证）、目标描述哈希存在且与当前工具链目标描述一致。任一失败即拒绝构建并给出稳定错误码。
- 只有显式更新命令（`li update`，M9 实现）可以改写锁文件；未变更依赖时不得改动内容。新增依赖、启用新特性或修改目标必须产生锁差异并在审计中显示。
- 发布包必须随包发布锁文件（或由包索引记录对应锁摘要）；`li publish` 必须校验锁文件签名。
- 恶意锁文件（路径逃逸、校验和不匹配、签名无效、循环依赖、重复包）必须被拒绝，错误信息不得泄露主机绝对路径。

## 4. 错误码（M9 起）

- 锁文件读写、解析、校验与更新使用 `LI-LOCK-*`（M9 注册）；解析前的清单与命名规则错误沿用 `LI-MANIFEST-*` 与 `LI-CFG-*`。新增错误码必须同步登记中英文 `diagnostics/codes.md`。
