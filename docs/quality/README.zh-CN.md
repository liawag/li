---
title: 里程碑记录索引
document_id: LI-DOC-INDEX-001
status: stable
milestone: M0
spec_version: 0.1.0
normative: false
language: zh-CN
---

# 里程碑记录索引

简体中文 | [English](README.md)

## 1. 目的与非目标

本目录保存 li 的非规范里程碑记录与交付证据。规范性文档位于 `docs/` 各模块目录，见[规范总索引](../README.zh-CN.md)。

- **范围内**：里程碑记录的命名、内容要求与清单（§3），非规范效力（§1.1），证据与规范条款的对应方式（§4）。
- **非目标**：本目录不定义技术条款，也不替代[门禁规范](../gates/README.zh-CN.md)；记录与门禁冲突时以门禁为准。

### 1.1 效力

本目录所有文档均为非规范文档（`normative: false`），只记录某里程碑当时的实现、验证与遗留事项。

- **REQ-QUALITY-01**：本目录文档**不得**新增规范性要求；需要约束实现的需求必须进入 `docs/` 下的规范模块。
- **REQ-QUALITY-02**：里程碑记录的结论**必须**能被该里程碑的验证命令或证据复核。

## 2. 术语引用

### 2.1 规范用语与术语

术语以[术语表](../glossary/README.zh-CN.md)为准；`必须`、`不得`、`应该`、`可以` 仅在本目录的检查清单中使用，不构成规范条款。

### 2.2 相关规范

- [门禁规范](../gates/README.zh-CN.md)：里程碑出口条件与证据格式。
- [规范总索引](../README.zh-CN.md)：规范性文档清单。
- [基准规范](../benchmarks/README.zh-CN.md)：性能与内存阈值的测量口径。

## 3. 接口契约

### 3.1 文档约定（REQ-QUALITY-10）

- 记录按里程碑命名，成对存放为 `mN.md`（英文）与 `mN.zh-CN.md`（中文），例如 `m10.en.md` 与 `m10.zh-CN.md`。
- 每篇记录保留 YAML 元数据（`document_id: LI-DOC-M<N>-001`、`normative: false`、`milestone: M<N>`）。
- 记录使用各里程碑当时的验证结果，后续变化由新里程碑记录或规范条款说明。

- **REQ-QUALITY-11**：里程碑记录**必须**中英文成对存在，且两份文件的标题层级序列一致。
- **REQ-QUALITY-12**：记录中的验证结论**必须**注明命令、环境（4 核/8GB）与结果；未运行的检查必须标注为未验证。

### 3.2 里程碑记录清单（REQ-QUALITY-13）

| 里程碑 | 版本 | 中文 | English |
|---|---|---|---|
| M0 | 0.1.0 | [m0.zh-CN.md](m0.zh-CN.md) | [m0.en.md](m0.en.md) |
| M1 | 0.2.0 | [m1.zh-CN.md](m1.zh-CN.md) | [m1.en.md](m1.en.md) |
| M2 | 0.3.0 | [m2.zh-CN.md](m2.zh-CN.md) | [m2.en.md](m2.en.md) |
| M3 | 0.4.0 | [m3.zh-CN.md](m3.zh-CN.md) | [m3.en.md](m3.en.md) |
| M4 | 0.5.0 | [m4.zh-CN.md](m4.zh-CN.md) | [m4.en.md](m4.en.md) |
| M5 | 0.6.0 | [m5.zh-CN.md](m5.zh-CN.md) | [m5.en.md](m5.en.md) |
| M6 | 0.7.0 | [m6.zh-CN.md](m6.zh-CN.md) | [m6.en.md](m6.en.md) |
| M7 | 0.8.0 | [m7.zh-CN.md](m7.zh-CN.md) | [m7.en.md](m7.en.md) |
| M8 | 0.9.0 | [m8.zh-CN.md](m8.zh-CN.md) | [m8.en.md](m8.en.md) |
| M9 | 0.10.0 | [m9.zh-CN.md](m9.zh-CN.md) | [m9.en.md](m9.en.md) |
| M10 | 1.0.0 | [m10.zh-CN.md](m10.zh-CN.md) | [m10.en.md](m10.en.md) |

## 4. 流程

1. 里程碑完成时按[门禁规范](../gates/README.zh-CN.md)收集证据。
2. 在该里程碑的 `mN.zh-CN.md` 与 `mN.en.md` 中记录交付范围、缺陷修复、验证结果、已知限制与待确认事项。
3. 在 §3.2 登记新记录，并在[规范总索引](../README.zh-CN.md) §3 登记新增规范。
4. 提交前运行 §9 脚本与 `scripts/check_docs.py`。

- **REQ-QUALITY-40**：里程碑记录的更新**必须**与对应规范或实现变更在同一里程碑内提交，并注明 4 核/8GB 验收环境。

## 5. 错误码

本目录不定义错误码。记录中引用的错误码以[错误码注册表](../diagnostics/codes.zh-CN.md)为准。

- **ERR-QUALITY-01**：记录中引用未登记错误码**必须**先修正记录或补充注册表登记。

## 6. 权限

本目录不定义权限。记录中涉及沙箱、FFI 或过程宏的结论以[权限模型](../permissions/README.zh-CN.md)为准。

- **REQ-QUALITY-60**：本目录条款**不得**被解释为授予运行时权限。

## 7. 量化指标

| 指标 | 目标 | 测量方法 | 样本量 | 口径 | 回退条件 |
|---|---|---|---|---|---|
| 记录成对 | 11 对记录均存在且标题深度一致 | 运行 §9 脚本 | 全量记录 | 精确计数 | 任一缺失或层级不一致即失败 |
| 覆盖 | 每个里程碑一篇记录 | §3.2 表计数 | 11 个里程碑 | 精确计数 | 少于 11 篇即失败 |

- **BENCH-QUALITY-01**：分母为里程碑总数 11；测量为 §9 脚本，样本为全部记录，回退为计数不等即失败。

## 8. 兼容版本

- 本目录为非规范记录，随里程碑累积；记录内容一经提交不改写历史结论，更正以新增说明方式给出。
- 目录与命名在 1.0.0 前稳定；迁移或重命名**必须**同步修复指向记录的链接。

- **REQ-QUALITY-80**：目录或命名变更**必须**修复全部指向本目录的链接并重跑 §9 脚本。

## 9. 验收用例

| 用例 | 类型 | 测试 | 通过标准 |
|---|---|---|---|
| AC-QUALITY-01 | 自动化脚本 | 运行本节脚本比较中英标题深度与记录对存在性 | 输出 `ok=True` |
| AC-QUALITY-02 | 明确测试项 | 检查 §3.2 表中每个链接可解析 | 缺失 0 个 |

```sh
python3 - <<'PY'
import re, sys
pairs = [('m%d.zh-CN.md' % i, 'm%d.en.md' % i) for i in range(11)]
def heads(t):
    d, f = [], False
    for l in t.splitlines():
        if l.startswith('```'):
            f = not f
            continue
        if not f:
            m = re.match(r'^(#{1,6})\s', l)
            if m:
                d.append(len(m.group(1)))
    return d
ok = True
for zh, en in pairs:
    zh_t = open('docs/quality/' + zh, encoding='utf-8').read()
    en_t = open('docs/quality/' + en, encoding='utf-8').read()
    if heads(zh_t) != heads(en_t):
        ok = False
        print('mismatch', zh, en)
print('pairs=%d ok=%s' % (len(pairs), ok))
sys.exit(0 if ok else 1)
PY
```
