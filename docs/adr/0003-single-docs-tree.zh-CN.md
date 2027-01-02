# ADR-0003：单一文档树与成对文件

简体中文 | [English](0003-single-docs-tree.en.md)

## 1. 状态

Accepted。

## 2. 背景

仓库此前按语言维护镜像文档树，并保存阶段性进度记录。镜像树导致链接重复与结构漂移，进度记录把交付叙述与规范内容混在一起。贡献者与工具需要解析两套路径树，且无法区分哪些内容是规范契约。

## 3. 决策

- 在 `docs/` 下保留单一文档树，按主题分组：`specification/`、`architecture/`、`development/`、`benchmarks/`、`adr/` 与 `glossary/`。
- 每篇文档在同一目录内成对存放：`README.md` 与 `README.zh-CN.md`，或 `<name>.en.md` 与 `<name>.zh-CN.md`；不使用 `README.en.md`。
- 不把进度流水记录作为文档保留。持久技术事实归其所属模块；发布历史记录在 `CHANGELOG.md`；架构决策记录在 `adr/`。
- 成对文件在同一提交内更新；`scripts/check_docs.py` 与 `li bilingual-check` 检查配对、链接、标题、措辞与错误码登记。

## 4. 后果

- 每篇文档只有一个规范路径；语言切换指向同目录的配对文件。
- 仓库链接、工具与测试都使用单一文档树；不得引用已移除的旧路径。
- 进度叙述不再作为规范内容接受；新的持久决策以 ADR 或规范条款记录。
