---
title: 文档索引
document_id: LI-DOC-INDEX-001
status: stable
milestone: M0
spec_version: 0.1.0
normative: false
language: zh-CN
---

# 文档索引

本目录保存 li 的非规范文档与里程碑记录；规范性规范位于 [`spec/zh-CN/`](../../spec/zh-CN/README.md)。英文版见 [`docs/en/README.md`](../en/README.md)。

## 1. 目的与读者

本索引面向维护者、评审者与发布人员，说明 `docs/zh-CN/` 与 `docs/en/` 的文档组织方式、文档清单与阅读路径。本目录中的文档均为非规范文档（`normative: false`）；规范条款与效力优先级以 `spec/` 下的规范及门禁为准。

| 读者 | 建议阅读 | 关注点 |
|---|---|---|
| 维护者与实现者 | §2、§3 | 文档位置、里程碑记录、相关规范入口 |
| 评审与审计人员 | §3、§4 | 里程碑证据、已知限制、元数据规则 |
| 发布人员 | §3 | 仓库入口与历史里程碑记录 |

## 2. 目录约定与非目标

- 文档按语言分树存放，不按里程碑建立子目录；同一相对路径下的中文与英文文件语义逐条对等，并在同一提交中同步修改（`AGENTS.md` R2）。
- 里程碑记录是文件而非目录，命名为 `m0.md`、`m1.md`、……；后续里程碑按同一规则新增 `mN.md`。
- 本索引不重复规范条款，也不替代门禁；规范效力与优先级见 [`spec/zh-CN/README.md`](../../spec/zh-CN/README.md) §6。

## 3. 文档清单

| 文档 | 说明 |
|---|---|
| [`m0.md`](m0.md) | M0 规范冻结里程碑记录：交付范围、关键定案、验收证据与已知限制 |
| [`m1.md`](m1.md) | M1 基础编译前端里程碑记录：交付范围、门禁证据、构建与发布、已知限制 |
| [`m2.md`](m2.md) | M2 类型系统与所有权里程碑记录：交付范围、范围决策、门禁证据与已知限制 |
| [`m3.md`](m3.md) | M3 自研 IR 与全领域语义冒烟里程碑记录：交付范围、决策、门禁证据与已知限制 |
| [`m4.md`](m4.md) | M4 首个原生后端 x86_64 里程碑记录：交付范围、设计契约、验收证据与已知限制 |
| [`m5.md`](m5.md) | M5 优化器与性能工作里程碑记录（frozen，0.6.0，`v0.6.0`）：优化管线、基准套件、门禁实测证据、R8 决定与验收记录 |
| [`m6.md`](m6.md) | M6 多架构与交叉编译里程碑记录（frozen，0.7.0，`v0.7.0`）：目标描述管线、`@cfg`、Tier 1/2 后端、链接器格式扩展、缺陷修复、验证证据与门禁 §8 对照 |
| [`m7.md`](m7.md) | M7 C 标准库、POSIX 兼容层与 FFI 边界里程碑记录（frozen，0.8.0，`v0.8.0`）：自研机器码兼容层、FFI 校验/接口描述/符号修饰、跨语言 C ABI 与黄金向量、缺陷修复、验证证据与门禁 §9 对照 |
| [`../../AGENTS.md`](../../AGENTS.md) | 工作规程（中英并列） |
| [`../../笔记.md`](../../笔记.md) | 实时笔记、决策日志与进度 |
| [`../../README.zh-CN.md`](../../README.zh-CN.md) | 仓库中文入口 |

## 4. 文档状态与元数据

本目录所有文档以 YAML 元数据开头，声明 `document_id`、`status`、`milestone`、`spec_version`、`normative` 与 `language` 字段；字段规则见 [`AGENTS.md`](../../AGENTS.md) R10。索引状态为 `stable`，已完成里程碑的记录状态为 `frozen`。

## 5. 相关文档

- [`spec/zh-CN/README.md`](../../spec/zh-CN/README.md)：规范总索引。
- [`spec/zh-CN/gates/README.md`](../../spec/zh-CN/gates/README.md)：M0–M10 验收门禁。
- [`docs/en/README.md`](../en/README.md)：英文文档索引。
- [`AGENTS.md`](../../AGENTS.md)：工作规程。
