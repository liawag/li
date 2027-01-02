# 变更日志

li 的重要变更记录在本文件中。版本号遵循语义化版本（`MAJOR.MINOR.PATCH`）；破坏性变更列在引入该变更的发布版本下。

## [未发布]

## [1.3.0] - 2027-01-02

### 新增

- 在 x86_64 Linux 上实现结构体支持：带标量字段（`i32`/`bool`/`f32`/`f64`）的 `struct` 声明、`let` 初始化中的结构体字面量、字段读取与可变字段赋值。结构体局部变量由语义分析展开为连续槽位，并降低为标量加载/存储。结构体参数/返回值、嵌套结构体、完整数组/字符串与泛型仍未实现。

## [1.2.0] - 2027-01-02

### 新增

- 在 x86_64 Linux 与测试用解释器中实现 `f32` 执行：带后缀的 `f32` 字面量、局部变量、参数、返回值、算术运算、一元取负与 IEEE 比较，后端使用 SSE 单精度指令。结构体、完整数组/字符串与泛型仍未实现，继续列为实现边界。

## [1.1.0] - 2027-01-02

### 新增

- 在 x86_64 Linux 与测试用解释器中实现 `f64` 执行：`f64` 字面量、局部变量、参数、返回值、算术运算（`+`、`-`、`*`、`/`）、一元取负与 IEEE 比较（`==`、`!=`、`<`、`<=`、`>`、`>=`，含 NaN 语义）。IR 新增 64 位浮点常量、浮点指令标志与槽位浮点元数据；含浮点的模块跳过仅面向整数的内联与优化阶段。`f32`、结构体、完整数组/字符串与泛型仍未实现，继续列为实现边界。

## [1.0.10] - 2027-01-02

### 新增

- 在 `README.md` 与 `README.zh-CN.md` 顶部及文档表格中加入官网链接（`https://liawag.github.io/li/`）。

## [1.0.9] - 2027-01-02

### 新增

- 在 `README.md`、`README.zh-CN.md` 以及官网首页与页脚加入 GitHub、Gitea（`https://gitea.com/liawag/li`）与 Codeberg（`https://codeberg.org/liawag/li`）仓库链接。
- 扩展官网首页：新增规模数据网格（34,681 行 C11、0 虚拟机、5 个原生后端、4 种输出格式、134 个官方库包、20 个领域分类、134 个错误码、25 个 CTest 套件）、3 张优势卡片、4 行对比表以及基准亮点卡片。

## [1.0.8] - 2027-01-02

### 新增

- 新增镜像工作流（`.github/workflows/mirror.yml`）：将 GitHub 仓库以镜像方式克隆，并使用 `MIRROR_SSH_KEY` 密钥把全部分支与标签推送到 Gitea（`gitea.com/liawag/li`）与 Codeberg（`codeberg.org/liawag/li`）。

## [1.0.7] - 2027-01-02

### 移除

- 移除官网头部与页脚的蓝色品牌图标，并移除站点图标，因为项目目前没有 logo。

## [1.0.6] - 2027-01-02

### 变更

- 从 `README.md` 与 `README.zh-CN.md` 删除“开发”章节；官网与文档检查说明保留在开发指南与官网 README 中。

## [1.0.5] - 2027-01-02

### 新增

- 官网首页新增优势与实测数据区块：li 的设计优势、与 C/Rust/Go 的能力对比，以及 2027-01-02 归档基准数据（4 项运行时微型基准相对 C `-O3` 与 Rust `--release` 的比值、冷编译与增量编译耗时，以及基准集第一版范围说明）。

## [1.0.4] - 2027-01-02

### 新增

- 新增 GitHub Pages 部署工作流（`.github/workflows/pages.yml`），以 Pages 基础路径设置 `NEXT_PUBLIC_BASE_PATH` 构建官网，并将 `website/out/` 发布到 <https://liawag.github.io/li/>。
- 官网新增 `basePath` 子路径部署支持：渲染后的文档链接自动添加前缀，`pnpm verify` 会拒绝缺少已配置基础路径的站内链接。

## [1.0.3] - 2027-01-02

### 新增

- 新增换设备交接文档 `HANDOVER.md`，记录环境准备、SSH 签名配置、常用构建与门禁命令、发布流程及已知限制。

### 移除

- 移除本地 `.githooks/pre-push` 签名校验钩子；提交与标签的签名要求仍保留，并在推送前手动验证。

## [1.0.2] - 2027-01-02

### 新增

- 在 `website/` 下新增基于 Next.js 静态导出的官方文档官网：由仓库成对 Markdown 文件渲染的默认英文路由与 `/zh/` 中文路由、浅色与深色主题、分组可折叠导航、滚动定位目录、支持 `Ctrl+K`/`Cmd+K` 的搜索弹窗、上一篇/下一篇、GitHub 编辑链接与代码块复制按钮。
- 新增 `website` CI 任务，执行 `pnpm install --frozen-lockfile`、`pnpm build` 与 `pnpm verify`；导出校验检查页面语言属性、主题引导、站内链接、双语路由配对，以及不残留原始 Markdown 链接。
- 新增双语文档 `website/README.md`、`website/README.zh-CN.md`，以及中文变更日志 `CHANGELOG.zh-CN.md`。
- 在 `.github/CODEOWNERS` 中新增 `/website/` 与 `/libs/` 的归属条目。

### 变更

- 按 deepseek-harness 风格重构 `README.md` 与 `README.zh-CN.md`：状态、安装、快速开始、仓库布局、文档索引、开发、社区、贡献与许可证。
- `libs/` 下的全部官方库以及清单规范、生成器与包测试统一声明 `Apache-2.0`，移除 `Apache-2.0 OR MIT` 双许可证选项，使编译器、工具链与官方库采用同一许可证。
- 开发文档补充官网构建与校验命令及 `website` CI 任务说明。

## [1.0.1] - 2027-01-02

### 新增

- 基准回归测试套件（`tests/run_benchmark_tests.py`），覆盖清单检查、计时/报告逻辑、冷编译/增量编译 JSON 输出，以及 Rust 可用时的运行基准冒烟测试。
- 4 项补充运行微型基准（`int_loop_sum`、`fib_rec`、`arith_mix`、`branch_heavy`）的 Rust 参考实现，以及 C `-O3 -march=native` 对比运行。
- 基准计时报告输出 min/P50/P95/P99/mean，并使用 Tukey IQR 剔除离群值；运行脚本记录 C、Rust 与 li 的比值和几何平均。
- 2027-01-02 在 4 CPU 亲和 / 约 8.2 GiB x86_64 宿主上的基准实测证据归档于 `benchmarks/results/2027-01-02-x86_64/`。

### 变更

- 文档重建为单一 `docs/` 目录树，按 `specification/`、`architecture/`、`development/`、`benchmarks/`、`adr/` 与 `glossary/` 分组。
- 文档中移除里程碑进度记录；持久技术事实归入对应的规范或架构文档。
- 从跟踪树中移除仓库内部工作规则与交接笔记；贡献约定归入 `CONTRIBUTING.md` 与开发文档。
- 冷编译与增量编译阈值以实测记录为依据：100 万行 `li build --no-cache` P50 1.834 秒 / P95 1.901 秒，峰值 RSS 472,180 KB；6 万行增量编译 P50 86.91 毫秒 / P95 88.90 毫秒，复用 7,499/7,501 个函数。4 项补充微型基准满足 §4.1 的数值标准（相对 C `-O3` 几何平均 1.134×，相对 Rust 1.420×）；基准集第一版的正式运行门禁因其 10 项基准均未实现而保持未判定。
- 版本策略要求每次发布按语义化版本递增版本号；本次发布因 1.0.0 以来的变更为向后兼容的文档、基准、测试与 CI 更新且不涉及编译器 API 或语言行为变化，递增 PATCH 至 1.0.1。

### 修复

- 基准文档不再把 4 项补充微型基准与基准集第一版混为一谈：基准集第一版包含 10 项基准且均未实现，正式套件运行门禁保持未判定。

## [1.0.0] - 2027-01-02

### 新增

- 自研编译器前端、类型/借用检查、IR、内联器、优化器，以及 x86_64、aarch64、riscv64、armv7 与 thumbv7em 原生后端。
- LIOBJ1 目标格式与自研静态链接器，为已声明目标生成 ELF64/ELF32、PE32+ 与 Mach-O 产物。
- 运行时对象，以及面向标准库规范符号列表的 C 标准库/POSIX 兼容对象。
- CLI 命令：`check`、`build`、`lex`、`ast`、`ir`、`ffi-desc`、`fmt`、`lint`、`doc`、`lsp`、`dap`、`bilingual-check`、`sandbox`、`manifest`、`lock`、`update`、`pkg`、`publish`、`install`、`keygen`、`site`、`audit` 与 `targets`。
- 独立工具 `li-fmt`、`li-lint`、`li-doc`、`li-lsp` 与 `li-dap`。
- 清单与锁文件校验、Ed25519 签名、内容寻址包管理与审计统计。
- 在 x86_64 Linux 上使用 seccomp-BPF 的能力沙箱。
- `libs/` 下的官方包树，带双语文档与包测试。
- 文档门禁（`scripts/check_docs.py`）、双语检查器，以及文档站点生成器与检查器。
- CI 与发布工作流、`install.sh` 与 `install.ps1`。

### 已知限制

- 编译器实现了语言规范的一个子集；结构体、浮点执行、完整数组/字符串与泛型已在规范中定义，但尚未实现。见 [`docs/architecture/README.zh-CN.md`](docs/architecture/README.zh-CN.md#6-当前实现边界)。
- 完整基准集与 Rust 基线尚未实现；运行与编译速度阈值标为 TBD。
- 能力沙箱仅限 x86_64 Linux；包索引传输为本地/内容寻址；密码学原语尚未经过侧信道审查。

### 破坏性变更

- 首次公开发布；不存在更早的公开版本。
