# 全领域覆盖矩阵

简体中文 | [English](README.md)

## 1. 目的与非目标

> 摘要：本规范定义 li 的全领域覆盖矩阵（full-domain coverage matrix），列出 20 个总分类（top-level category）、第一版子分类（subcategory）、覆盖等级（L0–L3）、各等级的验证要求与缺口处理规则。

- li 目标为**全领域语言**：同一语言、同一编译器、同一类型系统与同一 IR（中间表示，intermediate representation）覆盖应用与系统软件。本矩阵列出 20 个**总分类**（top-level category）、其第一版子分类（subcategory）以及每个覆盖等级必须满足的验证方式。
- 官方库（official library）源码目录固定为 `libs/<总分类>/<子分类>/<包名>/li.toml + src/`；包内可以用其他语言源文件作为显式 FFI 依赖，但官方库默认源码为 li（见 `AGENTS.md`）。总分类名与子分类名使用本矩阵的 ASCII 名称。
- 子分类清单固定为 1.0；调整须通过公开 RFC 与 `CHANGELOG.md` 记录进行，但**不得**取消总分类、**不得**在无替代条目时删除子分类。每个总分类至少覆盖 4 个子分类，单个子分类必须有归属包与验证用例。
- 发布门禁**必须**运行全部 20 个总分类的完整冒烟验收，缺一即门禁失败（见[质量与发布门禁](../../development/gates.zh-CN.md)）。

**非目标**：本规范不定义各领域的库 API、目标三元组与目标特性、性能数值门槛或具体测试实现；这些分别由库规范、[平台与架构 Tier 矩阵](../targets/README.zh-CN.md)、[基准规范](../../benchmarks/README.zh-CN.md)与[质量与发布门禁](../../development/gates.zh-CN.md)给出。

- **REQ-DOMAIN-02**：本文不得被解释为授予超出 §6 所列的权限；与其他规范冲突时按[术语表](../../glossary/README.zh-CN.md) §2.2 的归属划分处理。

## 2. 术语引用

### 2.1 规范用语与术语

- 本文使用 RFC 2119 风格用语：**必须**（MUST）为绝对要求，**不得**（MUST NOT）为绝对禁止，**应该**（SHOULD）可偏离但须记录理由，**可以**（MAY）为可选。
- 术语以[术语表](../../glossary/README.zh-CN.md)为准，包括：领域（domain）、总分类（top-level category）、子分类（subcategory）、官方库（official library）、语义冒烟（semantic smoke）与正式门禁（formal gate）。
- 阅读指南：库作者查阅 §4 定位所属分类与子分类，并按 §3、§5 确认目标覆盖等级与验证方式；质量与门禁维护者查阅 §5–§6 执行验收报告；平台与基准负责人结合 §7 的相关规范使用本矩阵。

### 2.2 相关规范

| 规范 | 与本矩阵的关系 |
|---|---|
| [术语表](../../glossary/README.zh-CN.md) | 领域、总分类、子分类、官方库与语义冒烟的权威定义。 |
| [平台与架构 Tier 矩阵](../targets/README.zh-CN.md) | 跨 Tier 目标验证的目标清单与特性定义。 |
| [性能、编译速度与内存基准](../../benchmarks/README.zh-CN.md) | L3 基准与验证环境记录口径。 |
| [质量与发布门禁](../../development/gates.zh-CN.md) | 对矩阵条目的门禁要求与失败处理。 |
| [语言规格总览](../language/README.zh-CN.md) | L0 核心语言能力与 `@cfg`/目标特性约束。 |

## 3. 接口契约


### 3.1 覆盖等级（REQ-DOMAIN-10）

| 等级 | 名称 | 定义 |
|---|---|---|
| L0 | 语言可表达 | 仅用核心语言（无标准库平台依赖）表达该领域的基本数据与算法；通过语义冒烟与原生后端执行 |
| L1 | 标准库支持 | 使用 `std` 的对应能力（文件、线程、网络、原子等）并有平台层测试 |
| L2 | 官方库覆盖 | `libs/<总分类>/<子分类>/<包名>/` 下至少一个通过单元/集成测试、双语文档与审计的包 |
| L3 | 生产级覆盖 | 通过性质测试/模糊测试（适用时）、性能基准、跨 Tier 目标验证、ABI/安全审计与双语文档检查 |

> 说明：覆盖等级描述验证深度而不是 API 冻结顺序；每个等级的最低验证要求以本表和 §5 为准。

### 3.2 总分类与子分类（20 个）（REQ-DOMAIN-11）

| # | 总分类（ASCII） | 中文名 | 第一版子分类 | 主要验证方式 |
|---|---|---|---|---|
| 1 | `system` | 系统 | process, fs, signals, memory, os-info, cli | 集成测试 + 故障注入 + 最低设备运行 |
| 2 | `concurrency` | 并发 | threads, sync, channels, async, atomics, parallel | 压力测试 +  loom 式模型检查（自研）+ 线程消毒审查（非 VM） |
| 3 | `network` | 网络 | sockets, http, websocket, dns, tls, quic | 本地回环集成 + 协议一致性向量 + 模糊测试 |
| 4 | `web` | Web | server, client, routing, template, middleware, forms | 端到端 HTTP 测试 + 注入/转义模糊测试 |
| 5 | `data` | 数据 | json, yaml, toml, csv, xml, binary-codecs, serialization | 往返性质测试 + 畸形输入模糊测试 + 黄金向量 |
| 6 | `database` | 数据库 | sql, sqlite, postgres, mysql, redis, orm, migrations | 容器外本地服务/嵌入式引擎集成 + 参数化注入测试 |
| 7 | `compute` | 计算 | math, linear-algebra, numeric, simulation, stats, optimization | 数值参考向量对照 + 误差界断言 + 基准 |
| 8 | `ai` | 人工智能 | tensors, autodiff, inference, training, tokenizers, model-formats | 数值梯度检查 + 模型推理对照 + 内存上限测试 |
| 9 | `embedded` | 嵌入式 | hal, gpio, uart, spi, i2c, rtos, dma | QEMU/硬件仿真或实板 + 中断延迟测量（记录环境） |
| 10 | `gui` | 图形界面 | windowing, widgets, layout, rendering, events, accessibility | 无头渲染黄金图 + 事件回放 + 可访问性树检查 |
| 11 | `media` | 媒体 | image, audio, video, codecs, streaming, fonts | 编解码往返 + 黄金媒体样本 + 流式内存测试 |
| 12 | `security` | 安全 | crypto, hash, mac, kdf, x509, auth, secrets, sandbox | 标准测试向量 + 侧信道审查清单 + 沙箱逃逸测试 |
| 13 | `text` | 文本 | unicode, regex, parsing, formatting, i18n, encoding, template | Unicode 一致性测试 + 正则/解析器模糊测试 + 双语黄金 |
| 14 | `automation` | 自动化 | cli, config, logging, scheduling, ci, process-runner, scripting | 端到端工作流 + 权限拒绝用例 + 退出码矩阵 |
| 15 | `tooling` | 工具链 | compiler, lsp, formatter, linter, docs, package-manager, debugger, build | 协议一致性 + 自举式工具测试 + 固定回归套件 |
| 16 | `testing` | 测试 | unit, integration, property, fuzz, snapshot, benchmark, mock | 自测框架 meta-测试 + 检测逃逸用例 + 可复现性 |
| 17 | `cloud` | 云 | http-server, rpc, queues, storage, observability, containers, serverless | 本地模拟服务集成 + 故障/重试/幂等测试 |
| 18 | `game` | 游戏 | math, ecs, input, audio, renderer, physics, asset, scripting | 确定性帧回放 + 物理参考向量 + 性能基准 |
| 19 | `science` | 科学 | units, plotting, statistics, simulation, bio, chem, geospatial | 参考数据集对照 + 数值误差界 + 跨目标一致性 |
| 20 | `ffi` | 跨语言边界 | c-abi, bindgen, dynamic-loading, inline-asm, cpp-via-c, posix-bridge | C ABI 符合性套件 + 绑定生成黄金 + 展开边界测试 |

- `web` 仅覆盖由自研后端生成的原生服务端/客户端与原生嵌入库；**不**提供 WebAssembly 或浏览器字节码目标（见 `AGENTS.md` R5）。浏览器侧通过显式 JS FFI 或原生服务 API 集成。
- `database`、`network`、`cloud` 的集成测试若需要外部服务，必须使用本地模拟器或明确记录环境；不得依赖网络可达性作为默认门禁。
- `embedded`、`game` 的目标专用验证允许使用硬件仿真器/实板；环境与结果必须记录（[基准规范](../../benchmarks/README.zh-CN.md) 口径）。无实板时标为“未验证”，不得声称通过。

### 3.3 验证方式总则（REQ-DOMAIN-12）

#### §5.1 语义冒烟与证据

- 每个矩阵条目至少有一个**语义冒烟**用例（可重复、自校验、无需人工判断）：输入固定、期望输出/错误码固定，退出码为 0/非 0 明确。发布门禁必须实际运行并记录命令、输出摘要与时间。

#### §5.2 未定义行为边界与 `unsafe` 契约

- 涉及未定义行为边界的域（`system`、`concurrency`、`security`、`ffi`、`embedded`）必须有针对 `unsafe` 契约的负向用例：违反契约时必须由工具诊断、沙箱阻止或测试预期捕获，不能静默成功。

#### §5.3 数据、输入与资源上限

- 涉及数据的域（`data`、`text`、`network`、`web`、`database`、`cloud`）必须有畸形/恶意输入用例与资源上限用例；反序列化和协议解析不得触发终止（panic）。

#### §5.4 数值与跨目标一致性

- 涉及数值的域（`compute`、`ai`、`game`、`science`）必须标注误差口径与参考来源；浮点严格模式（strict IEEE 754 mode）结果与 Tier 目标无关。

#### §5.5 并发与确定性

- 涉及并发的域必须提供确定性压力/模型检查用例与线程数、时长记录；不得只跑一次“看起来通过”。

#### §5.6 L3 官方库要求

- L3 要求在每个总分类至少有一个带双语文档、审计统计、基准结果和跨目标记录的官方库包；验收以 `libs/` 实际内容与运行日志为准。
- 当前交付：20 个总分类的 L2 官方库包（覆盖全部子分类的至少一个子项）；L3 覆盖为每个总分类 1 个包，清单见 `libs/L3_PACKAGES.txt`，证据由 `scripts/gen_l3_evidence.py` 生成。

## 4. 流程


1. 按 §4 的 20 个总分类登记领域库。
2. 按 §3 的覆盖等级评定 L0–L3 并给出证据。
3. 按 §5 的验证方式运行语义冒烟与边界测试。
4. 缺口登记到 §6 并随版本变更。

- **REQ-DOMAIN-40**：实现**必须**按上述流程顺序执行本规格；任一步失败不得产出被验收的构建产物。

## 5. 错误码

- **ERR-DOMAIN-01**：本文列出的错误行为**必须**以 §5 所示或[错误码注册表](../diagnostics/codes.zh-CN.md)登记的稳定错误码报告；未登记错误码不得出现在发布构建中。

本文不引入独立错误码。下列是 §3 引用的错误码，全部登记在[错误码注册表](../diagnostics/codes.zh-CN.md)，含义以该表为准：

（无）

## 6. 权限


- **REQ-DOMAIN-60**：本文条款不得被解释为授予文件、网络、进程或环境变量访问权限；权限授予、声明与强制以[权限模型](../permissions/README.zh-CN.md)为准。

## 7. 量化指标

| 指标 | 目标 | 测量方法 | 样本量 | 口径 | 回退条件 |
|---|---|---|---|---|---|
| 错误码引用 | 正文引用的错误码均在注册表登记 | 运行 `python3 scripts/check_docs.py` | 全量错误码 | 精确计数 | 存在未登记码即门禁失败 |
| 性能阈值 | 本文不设数值性能阈值 | 由[基准规范](../../benchmarks/README.zh-CN.md)的 `BENCH-*` 条款给出 | 按基准规范 | 按基准规范 | 未实测不得声称通过 |

各领域覆盖等级按当前仓库交付清点，未对全部 20 个分类逐项运行 §5 验证（TBD：缺全量领域测试集，解除条件为各分类具备可运行的冒烟与边界用例）。


## 8. 兼容版本

- 本文档固定为规范版本 1.0.0（状态 `frozen`）；语义变更只能由新 edition 引入，并至少提前一个 edition 给出废弃警告。
- 错误码与错误行为保持稳定；新增或改变错误码**必须**更新[错误码注册表](../diagnostics/codes.zh-CN.md)并保持中英成对。
- **REQ-DOMAIN-80**：版本变化**必须**按[门禁规范](../../development/gates.zh-CN.md)记录证据；未在目标矩阵声明的目标不得被声称为已支持。

## 9. 验收用例

| 用例 | 类型 | 测试 | 通过标准 |
|---|---|---|---|
| AC-DOMAIN-02 | 明确测试项 | 20 个总分类均有条目且覆盖等级与证据对应；缺口清单与门禁记录一致 | 用例全部通过，无未预期失败 |
| AC-DOMAIN-03 | 自动化脚本 | 检查正文所有错误码均在注册表登记 | 未登记错误码 0 个 |

### 9.1 验证关注点

- 任何总分类缺少 L2 包，或缺少 L3 覆盖，即触发门禁失败（见[质量与发布门禁](../../development/gates.zh-CN.md)）；不得以“后续补”规避。
- 新增总分类必须经负责人批准，并同步更新本矩阵、`libs/` 布局、门禁与 `CHANGELOG.md`；新增子分类须同步更新清单与测试。
- 每次发布验收报告必须列出本矩阵通过条目数/总条目数、未覆盖条目及理由；未运行项标“未验证”。

**失败模式**：矩阵条目缺少归属包、子分类清单未固定、需要外部服务的测试依赖网络可达性、`unsafe` 契约违例被静默接受、或把未运行项报告为通过，均构成对应门禁的失败条件；L3 缺失触发发布门禁失败。

