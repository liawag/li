# 架构决策记录

简体中文 | [English](README.md)

## 1. 目的

ADR 记录编译器架构、对象与链接模型、安全边界与仓库结构方面推翻成本较高的决策。每条 ADR 包含状态（`Proposed`、`Accepted`、`Superseded` 或 `Rejected`）、背景、决策与后果。规范行为仍以[规范文档](../specification/README.zh-CN.md)为准；ADR 解释契约存在的原因并链接到约束它的文档。

## 2. 索引

| ADR | 标题 | 状态 |
|---|---|---|
| [0001](0001-object-format.zh-CN.md) | LIOBJ1 目标格式与自研静态链接 | Accepted |
| [0002](0002-capability-sandbox.zh-CN.md) | 不依赖虚拟机的能力沙箱 | Accepted |
| [0003](0003-single-docs-tree.zh-CN.md) | 单一文档树与成对文件 | Accepted |

## 3. 变更规则

新 ADR 以成对的 `.en.md`/`.zh-CN.md` 文件加入，并在同一变更中登记到 §2。修改已接受 ADR 的决策需要新增一条 ADR，将旧条目标为 `Superseded`，不删除旧文件。影响规范的决策变更还必须同步更新规范与 `CHANGELOG.md`。
