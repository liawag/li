# li 文档

简体中文 | [English](README.md)

本目录树包含 li 项目的规范、架构说明、开发指南、基准方法、架构决策记录（ADR）与术语。所有文档均在同一目录内按中英文成对维护。

## 1. 目录结构

| 目录 | 内容 | 入口 |
|---|---|---|
| `guide/` | 当前已实现语言子集的实用语法指南 | [guide/README.zh-CN.md](guide/README.zh-CN.md) |
| `specification/` | 语言、标准库、链接器、诊断、权限、清单、目标、领域与双语的规范性规范 | [specification/README.zh-CN.md](specification/README.zh-CN.md) |
| `architecture/` | 编译管线、模块边界、数据流、ABI 与内存模型引用、实现边界 | [architecture/README.zh-CN.md](architecture/README.zh-CN.md) |
| `development/` | 构建、测试、调试、发布、版本、CI 与发布门禁 | [development/README.zh-CN.md](development/README.zh-CN.md) |
| `benchmarks/` | 基准环境、可复现测量方法与阈值状态 | [benchmarks/README.zh-CN.md](benchmarks/README.zh-CN.md) |
| `adr/` | 架构决策记录 | [adr/README.zh-CN.md](adr/README.zh-CN.md) |
| `glossary/` | 术语与条款 ID 约定 | [glossary/README.zh-CN.md](glossary/README.zh-CN.md) |

## 2. 阅读顺序

1. 先读[术语表](glossary/README.zh-CN.md)，了解术语与 RFC 2119 约定。
2. 再读[架构总览](architecture/README.zh-CN.md)，了解编译器结构与当前实现边界。
3. 阅读[语言规范](specification/language/README.zh-CN.md)，并按工作内容在[规范索引](specification/README.zh-CN.md)中选择对应模块。
4. 修改构建、测试或发布行为前，阅读[开发指南](development/README.zh-CN.md)与[发布门禁](development/gates.zh-CN.md)。
5. 发布性能数字前，阅读[基准规范](benchmarks/README.zh-CN.md)。

## 3. 校验命令

| 命令 | 检查内容 |
|---|---|
| `python3 scripts/check_docs.py` | 文档配对、相对链接、标题结构、措辞限制与正文引用的错误码登记 |
| `<build>/li bilingual-check --root .` | 配对文件、关键字表、错误码注册表、CLI 帮助与公开 API 文档注释 |
| `<build>/li site --check` | 生成站点使用的文档链接与双语页面配对 |

## 4. 文档规则

- 每篇文档为纯 Markdown，不带 YAML 元数据；命名为 `README.md`/`README.zh-CN.md` 或 `<name>.en.md`/`<name>.zh-CN.md`；不使用 `README.en.md`。
- 成对文件保持标题层级、条款 ID、错误码、命令与数字一致；译文措辞可以不同，契约必须相同。
- 实测值注明机器、命令、样本与统计口径；未实测阈值标为 `TBD（缺少测量依据）`。
- 链接与措辞检查在仓库 CI 工作流中执行，见[开发指南](development/README.zh-CN.md)。
