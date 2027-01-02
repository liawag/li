# li 项目交接文档（换设备用）

本文件用于把开发工作从当前设备迁移到新设备。内容包含当前仓库状态、环境与签名配置、常用命令、文档与门禁规则、发布流程和已知限制。**本文件不包含任何密码、Token、私钥或恢复码；迁移密钥时请通过安全渠道自行复制，不要写入仓库或聊天记录。**

- 生成日期：2027-01-02（GMT+8）
- 仓库：<https://github.com/liawag/li.git>（默认分支 `main`）
- 当前版本：`1.0.2`（标签 `v1.0.2`，提交 `d384098`）
- 说明：本文件是换设备交接用的临时文档，位于仓库根目录，不属于 `docs/` 规范文档，也不在中英文配对门禁范围内；交接完成后如不再需要，可直接删除并签名提交推送。

## 1. 一句话现状

项目已经具备可构建、可测试、可发布的完整状态：`v1.0.2` 的 CI 与 Release 工作流均已通过，GitHub Release 已发布（21 个附件），工作区干净，没有未完成的任务。最新一轮改动包括：

- 重写 `README.md` 与 `README.zh-CN.md`（参考 deepseek-harness 的信息结构）。
- 在 `website/` 新增 Next.js 文档官网：默认英文、`/zh/` 中文、浅色/深色主题、分组侧边栏、目录滚动定位、搜索、上一篇/下一篇、代码复制、GitHub 编辑链接、移动端抽屉。
- 官方库 `libs/`、清单规范、生成器、测试夹具统一为 `Apache-2.0`，移除 `Apache-2.0 OR MIT` 中的 MIT。
- 新增 `CHANGELOG.zh-CN.md`；`.github/CODEOWNERS` 增加 `/website/` 与 `/libs/` 归属；CI 新增 `website` 任务。

最近版本记录：

| 版本 | 标签 | 提交 | 说明 |
|---|---|---|---|
| `1.0.2` | `v1.0.2` | `d384098` | 文档官网、README 重写、许可证统一、双语变更日志 |
| `1.0.1` | `v1.0.1` | `c5e3781` | 基准回归测试、基准文档修复、SemVer 版本规则 |
| `1.0.0` | `v1.0.0` | `473a725` | 首次公开发布 |

`v1.0.2` 发布时的验证结果：

- CI run `53304605261`：成功（`lint`、`website`、`test` 三个任务全部通过）。
- Release run `53304608821`：成功，Release 发布时间 `2027-01-02T13:36:38Z`，共 21 个附件。

## 2. 新设备环境准备

### 2.1 依赖

| 依赖 | 版本/说明 |
|---|---|
| Git | 任意较新版本 |
| C 编译器 | Clang 或 GCC，支持 C11；Windows 构建使用 ClangCL |
| CMake | 3.20 或更新 |
| Ninja | 可选生成器；发布与 CI 使用 Ninja |
| Python 3 | 仓库脚本与 Python 测试套件 |
| POSIX shell | Linux/macOS 上运行 `scripts/build.sh` 与 `tests/*.sh` |
| PowerShell | 仅 Windows 上检查 `install.ps1` |
| Node.js | 20.9 或更新；CI 使用 Node 22 |
| pnpm | CI 使用 `pnpm/action-setup@v4` 且 `version: 12`（当前开发环境为 pnpm 12.16.1） |
| Rust（可选） | 运行基准相关脚本时使用；缺少 Rust 时部分基准冒烟项会跳过 |
| GitHub CLI `gh`（推荐） | 查看 CI、Release 与手动触发工作流 |

### 2.2 克隆仓库

```sh
git clone https://github.com/liawag/li.git
cd li
```

注意：原先的 `.githooks/pre-push` 签名校验钩子已移除，仓库不再在本地推送前自动校验签名；签名要求仍需按 §3 手动执行并在推送前自行验证。

## 3. Git 身份、GitHub 认证与 SSH 签名（不含任何密钥内容）

### 3.1 推送签名要求

仓库原先的 `.githooks/pre-push` 钩子已移除，本地推送不再自动拦截未签名对象，但发布与协作规则不变：

- 每个提交必须使用 SSH 签名（`git commit -S`）。
- 每个发布标签必须是带签名的附注标签（`git tag -s`），且标签指向的提交也必须签名有效。
- 签名公钥应与 `/root/.ssh/id_ed25519.pub` 一致，并登记在 `allowed_signers` 中。
- 推送前应手动运行 `git verify-commit` 与 `git verify-tag` 确认签名有效。

### 3.2 新设备上的密钥设置

有两种方式，二选一：

1. **安全迁移原密钥**：通过可信离线方式把原设备上的 SSH 密钥复制到新设备的同一路径 `/root/.ssh/id_ed25519` 与 `/root/.ssh/id_ed25519.pub`，并确保私钥权限为 `600`。不要通过 Git、聊天或网盘公开传输私钥。
2. **生成新密钥**：在 GitHub 账号中把新公钥同时添加为认证密钥与签名密钥，然后确认路径与钩子一致。

生成新密钥的示例命令：

```sh
ssh-keygen -t ed25519 -C "li signing" -f /root/.ssh/id_ed25519 -N ""
chmod 600 /root/.ssh/id_ed25519
# 在 GitHub Settings -> SSH and GPG keys 中添加 /root/.ssh/id_ed25519.pub
# 或使用已登录的 gh：gh ssh-key add /root/.ssh/id_ed25519.pub --type signing
```

如果新设备不是 Linux `root` 用户，`/root/.ssh/...` 路径不存在。此时要么把密钥放到等价路径，要么调整 `gpg.ssh.allowedsignersfile` 中的路径（如需要）。请根据新设备实际用户目录调整。

### 3.3 Git 本地配置

沿用历史提交的 `user.name` 与 `user.email`（可用 `git log -1 --format='%an <%ae>'` 查看），然后设置：

```sh
git config --local user.name "<历史提交用户名>"
git config --local user.email "<历史提交邮箱>"
git config --local gpg.format ssh
git config --local user.signingkey /root/.ssh/id_ed25519.pub
git config --local commit.gpgsign false
git config --local tag.gpgsign false
git config --local gpg.ssh.allowedsignersfile /root/.ssh/allowed_signers
```

生成允许签名者文件（principal 必须用双引号包裹，格式为 `"Name <email>"`）：

```sh
principal="$(git log -1 --format='%an <%ae>')"
printf '"%s" %s\n' "$principal" "$(cat /root/.ssh/id_ed25519.pub)" > /root/.ssh/allowed_signers
```

验证已有对象：

```sh
git verify-commit HEAD
git verify-tag v1.0.2
```

两条命令都应输出 `Good "git" signature`。

### 3.4 提交、打标签与推送

```sh
git status
git add -A
git commit -S -m "type: 英文摘要 / 中文摘要"
git tag -s vX.Y.Z -m "li vX.Y.Z"
git log --oneline -2
git push origin main
git push origin vX.Y.Z
```

`commit.gpgsign` 和 `tag.gpgsign` 为 `false`，依靠显式 `-S` 与 `git tag -s` 签名，避免自动化操作被意外签名失败阻断；不要省略 `-S`。

### 3.5 GitHub 认证

在新设备用 `gh auth login` 或 SSH 认证登录 GitHub。**不要把任何 Token、密码、私钥写入仓库文件、提交信息、聊天记录或交接文档。** 如需要 Token，应由用户本人在新设备上交互式登录生成并保存在本地凭据管理中。

## 4. 仓库结构

| 路径 | 作用 |
|---|---|
| `src/`、`include/` | C11 编译器、运行时与命令行工具实现 |
| `tests/` | C 测试、Python 测试脚本、shell 端到端测试 |
| `benchmarks/` | 基准脚本、Rust/C 参考实现与归档结果 |
| `docs/` | 规范、架构、开发、基准、ADR、术语等中英文文档（共 68 个 Markdown 文件） |
| `libs/` | 134 个官方库包，每个包含 `li.toml`、`src/`、`docs/en.md`、`docs/zh-CN.md`，全部 `Apache-2.0` |
| `website/` | Next.js 16 文档官网，静态导出到 `website/out/`（不提交） |
| `scripts/` | `build.sh`、`check_docs.py`、`gen_libs.py`、`gen_targets.py`、`gen_l3_evidence.py`、`gen_xid.py` |
| `targets/`、`cmake/` | 交叉目标描述与 CMake 支持文件 |
| `install.sh`、`install.ps1` | 发布包安装脚本 |
| `.github/workflows/ci.yml` | 推送 `main` 与 PR 的 CI：`lint`、`website`、`test` 三个任务 |
| `.github/workflows/release.yml` | `v*` 标签或手动触发发布，构建原生 Linux x86_64 与跨目标产物，生成 `SHA256SUMS` 并发布 GitHub Release |
| `.github/workflows/pages.yml` | 构建官网静态导出并发布到 GitHub Pages（<https://liawag.github.io/li/>） |
| `.github/CODEOWNERS` | 默认及分路径归属均为 `@liawag`（含 `/website/`、`/libs/`） |

## 5. 常用构建与验证命令

### 5.1 构建与测试

```sh
./scripts/build.sh
```

等价手动命令：

```sh
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/li --version
```

当前基线（2027-01-02，`v1.0.2`）：

- `ctest`：25 项全部通过（`100% tests passed, 0 tests failed out of 25`）。
- `./build/li --version`：输出 `li 1.0.2`。
- 其他测试脚本见 `docs/development/README.md` 第 2 节：`tests/run_tests.sh`、`tests/run_ffi_tests.sh`、`tests/run_native_smoke.sh`、`tests/run_smoke.sh`、`tests/run_diagnostics.sh`、`tests/run_tools_tests.py`、`tests/run_pkg_tests.py`、`tests/run_cross_tests.py`、`tests/run_benchmark_tests.py`。

### 5.2 文档与站点门禁

```sh
python3 scripts/check_docs.py
./build/li bilingual-check --root .
./build/li site --check
```

当前基线：`check_docs.py` 扫描 83 个 Markdown（其中 68 个在 `docs/` 下）0 错误；`bilingual-check` 5 项通过；`site --check` 检查 1335 条链接 0 错误。文档增删后数量会变化，但错误数必须为 0。

### 5.3 官网构建与校验

```sh
cd website
pnpm install --frozen-lockfile
pnpm build
pnpm verify
pnpm typecheck
```

当前基线：导出 81 个静态页面、38 对双语文档路由、5798 条站内链接、0 错误。构建产物在 `website/out/`，不提交；本地预览可用：

```sh
python3 -m http.server 4173 --bind 127.0.0.1 -d out
```

### 5.4 CI 状态查询

```sh
gh run list --limit 5
gh run watch <run-id> --exit-status
gh release view v1.0.2
```

## 6. 文档规范与门禁规则

所有产品文档位于 `docs/`，按目录分组：

- `docs/specification/`：语言、库、链接器、诊断、权限、清单、目标、领域、双语规范。
- `docs/architecture/`：编译流水线、模块边界、数据流、ABI/内存模型参考、当前实现边界。
- `docs/development/`：环境、测试、调试、CI、发布、版本策略与发布门禁。
- `docs/benchmarks/`：基准环境、测量方法与阈值状态。
- `docs/adr/`：架构决策记录。
- `docs/glossary/`：术语与条款编号约定。

硬性规则：

- 命名：`README.md` 配 `README.zh-CN.md`；其他文档为 `<name>.en.md` 配 `<name>.zh-CN.md`；禁止 `README.en.md`；每个文档目录必须有 `README.md` 和 `README.zh-CN.md`。
- 成对文件必须保持标题层级、条款编号、错误码、命令与数字一致；措辞可以不同，契约不能不同。
- 每个文档首行保留语言切换链接；正文为纯 Markdown，不使用 YAML front matter。
- 文档不得包含 emoji 与 `check_docs.py` 定义的禁用措辞。
- 根目录受门禁覆盖的文档清单定义在 `scripts/check_docs.py` 的 `ROOT_DOCS` 中（包含 `README.md`、`CONTRIBUTING.md`、`SECURITY.md`、`SUPPORT.md`、`ARCHITECTURE.md`、`CODE_OF_CONDUCT.md`、`CHANGELOG.md` 及各自的 `.zh-CN.md`，以及 `CHANGELOG.zh-CN.md`）。新增根目录正式文档若需纳入门禁，必须把文件名加进 `ROOT_DOCS`。
- 修改文档后必须运行第 5.2 节三项命令；修改官网相关内容还要运行第 5.3 节命令。

## 7. 官网 `website/` 说明

- 技术栈：Next.js `16.5.3`、React `19.3.1`，App Router，`output: "export"`，`trailingSlash: true`，`images.unoptimized: true`，`experimental.globalNotFound` 配合 `app/global-not-found.tsx` 生成 404 页面。
- 路由：`/`（英文首页）、`/zh/`（中文首页）、`/docs/` 与 `/docs/<slug>/`（英文文档）、`/zh/docs/` 与 `/zh/docs/<slug>/`（中文文档）。
- 多根布局：`app/(en)/layout.tsx` 输出 `<html lang="en">`，`app/(zh)/layout.tsx` 输出 `<html lang="zh-CN">`；两个布局都内联主题引导脚本，在首次绘制前从 `localStorage`（键 `li-theme`）或系统偏好设置 `document.documentElement.dataset.theme`，避免主题闪烁。
- 内容来源：`website/lib/docs.ts` 在构建时从仓库根目录读取成对 Markdown（`REPO_ROOT = path.resolve(process.cwd(), "..")`），剥离标题与语言切换行，提取描述和目录（深度 <= 3），用 `unified`/`remark-parse`/`remark-gfm`/`remark-rehype`/`rehype-slug`/`rehype-autolink-headings`/`rehype-stringify` 渲染；相对 `.md` 链接改写为站内路由或 GitHub blob 链接。
- 页面与侧边栏定义：`website/lib/nav.ts` 中的 `PAGES`（38 个文档路由）与 `GROUPS`（`guide`、`development`、`reference`、`project` 四组）；版本常量 `SITE.version` 当前为 `1.0.2`；界面双语文案也在该文件中。
- 交互功能：`SiteHeader`（品牌、顶部导航、搜索、语言切换、主题切换、GitHub、移动菜单）、`DocsShell`（可折叠侧边栏、移动抽屉、右栏目录）、`Toc`（滚动高亮）、`SearchDialog`（`Ctrl+K`/`Cmd+K`，索引标题/分组/正文标题/描述）、`CodeEnhancer`（代码块复制按钮）、`DocPage`（面包屑、编辑链接、上一篇/下一篇）、`HomePage`（首页区块）。
- 新增文档页面：在 `docs/` 或根目录添加中英文成对文件，在 `website/lib/nav.ts` 添加一条 `PAGES` 记录，然后执行第 5.2 与 5.3 节全部检查。
- 部署现状：`.github/workflows/pages.yml` 在 `main` 更新官网或文档时以 `NEXT_PUBLIC_BASE_PATH=/li` 构建并发布 `website/out/` 到 GitHub Pages（<https://liawag.github.io/li/>）。
- 官网 CI：`.github/workflows/ci.yml` 的 `website` 任务在 `ubuntu-26.04` 上执行 `pnpm install --frozen-lockfile`、`pnpm build`、`pnpm verify`。

## 8. 版本、许可证与发布流程

### 8.1 SemVer 规则

- 版本号格式 `MAJOR.MINOR.PATCH`，每次发布都必须递增版本号，不能改了多次版本号不变。
- 向后兼容的修复、文档、测试或 CI 变更递增 PATCH；向后兼容的新功能递增 MINOR；破坏性变更递增 MAJOR。
- 发布标签为带签名的附注标签 `v<version>`，且标签指向的提交必须已签名。

### 8.2 发版时必须同步修改的位置

1. `CMakeLists.txt`：`project(li VERSION x.y.z LANGUAGES C)`
2. `src/main.c`：`#define LI_VERSION "x.y.z"`
3. `website/package.json`：`"version": "x.y.z"`
4. `website/lib/nav.ts`：`SITE.version`
5. `README.md` 与 `README.zh-CN.md` 的 `Current release` / `当前发布版本`
6. `docs/glossary/README.md` 与 `README.zh-CN.md` 中当前发布版本
7. `docs/development/gates.en.md` 与 `gates.zh-CN.md` 第 1.3 节的当前发布版本与示例标签
8. `CHANGELOG.md` 与 `CHANGELOG.zh-CN.md`：新增对应版本条目，两边的标题层级保持一致
9. 重建后确认 `./build/li --version` 输出新版本

### 8.3 发布步骤

1. 修改代码/文档，补齐中英文文档与测试。
2. 按第 8.2 节同步版本号，更新 `CHANGELOG.md` 与 `CHANGELOG.zh-CN.md`。
3. 运行第 5 节全部验证命令并确保通过。
4. 签名提交：`git commit -S -m "release: vX.Y.Z ... / 发布 vX.Y.Z：..."`。
5. 签附注标签：`git tag -s vX.Y.Z -m "li vX.Y.Z"`。
6. 推送 `main` 与标签：`git push origin main && git push origin vX.Y.Z`。
7. 用 `gh run list` / `gh run watch` 确认 CI 与 Release 均成功，并检查 GitHub Release 附件（`v1.0.2` 为 21 个附件）。

### 8.4 许可证

- 仓库根 `LICENSE` 为 Apache-2.0。
- 编译器、工具链、官方库 `libs/`、清单规范示例、生成器、测试夹具与贡献指南均统一为 `Apache-2.0`，**不要再引入 MIT 或 `Apache-2.0 OR MIT`**。
- 官方库的 `li.toml` 使用 `license = "Apache-2.0"`；库文档中英文都写 `Apache-2.0`。

## 9. 已知限制与注意事项

- 编译器只实现语言规范的一个子集；`f32`/`f64` 算术、比较、参数与返回值与标量字段结构体（局部变量、字面量、字段读写）已在 x86_64 Linux 实现，完整数组/字符串与泛型已在规范中定义但尚未实现，详见 `docs/architecture/README.md` 第 6 节当前实现边界。
- 基准套件第一版（`benchmark suite v1`）共 10 项基准，目前均未实现，正式运行门禁保持未判定；`int_loop_sum`、`fib_rec`、`arith_mix`、`branch_heavy` 只是 4 项补充微型基准，不要写成“套件 10 项中的 4 项已实现”。
- 能力沙箱仅支持 x86_64 Linux；包索引传输为本地/内容寻址；密码学原语尚未经过侧信道审查。
- 构建产物 `build/`、官网 `website/node_modules/`、`website/.next/`、`website/out/`、`website/next-env.d.ts` 已被忽略，不要提交。
- 不要提交 `HANDOVER.md` 以外的临时笔记；如后续不再需要本交接文档，删除后签名提交即可。

## 10. 换设备恢复检查清单

- [ ] 已克隆仓库并配置本地 Git 身份与 SSH 签名。
- [ ] 已配置 GitHub 认证、SSH 签名密钥、`allowed_signers` 以及本地 Git 身份。
- [ ] `git verify-commit HEAD` 与 `git verify-tag v1.0.2` 均通过。
- [ ] 已构建并确认 `./build/li --version` 输出 `li 1.0.2`。
- [ ] `ctest` 25 项通过，`check_docs.py`、`bilingual-check`、`site --check` 均 0 错误。
- [ ] `cd website && pnpm install --frozen-lockfile && pnpm build && pnpm verify && pnpm typecheck` 通过。
- [ ] `gh auth status` 正常，`gh run list --limit 2` 显示最新 CI 与 Release 成功。
- [ ] 已阅读 `docs/development/README.md` 与 `docs/development/gates.en.md`（或中文版）。

## 11. 交接提示词（复制到新设备的 AI 会话）

```text
你是接手 li 语言编译器项目的工程助手。请先完整读取仓库根目录的 HANDOVER.md，再读取 docs/README.md、docs/development/README.md、docs/development/gates.zh-CN.md 与 CONTRIBUTING.zh-CN.md，然后向我简要复述当前状态与约束后再开始工作。

项目信息：
- 仓库：https://github.com/liawag/li.git，分支 main，当前版本 1.0.2（标签 v1.0.2，提交 d384098），CI 与 Release 均已通过，工作区干净。
- 技术栈：C11 编译器与工具链（CMake + Clang + Ninja，25 项 CTest）；134 个官方库包（libs/）；website/ 为 Next.js 16 静态导出官网（默认英文、/zh/ 中文、浅色/深色主题）；Python/shell 测试与文档门禁。

必须遵守的规则：
1. 每次提交必须使用 SSH 签名：git commit -S；发布标签必须用 git tag -s 创建附注标签；推送前确认 git verify-commit 与 git verify-tag 通过。
2. 版本号遵循 SemVer，每次发布都要递增，并按 HANDOVER.md 第 8.2 节同步所有位置，更新 CHANGELOG.md 与 CHANGELOG.zh-CN.md；发布后确认 CI 与 Release 全绿。
3. 所有正式文档必须中英文成对并保持标题层级、条款编号、错误码、命令与数字一致；修改文档后运行：python3 scripts/check_docs.py、./build/li bilingual-check --root .、./build/li site --check；修改官网后再运行 cd website && pnpm build && pnpm verify && pnpm typecheck。
4. 许可证统一为 Apache-2.0，编译器、工具链与 libs/ 官方库均不得重新引入 MIT 或 Apache-2.0 OR MIT。
5. 已知限制：编译器只实现语言子集；benchmark suite v1 的 10 项基准均未实现且正式运行门禁未判定，4 项只是补充微型基准；不要夸大完成度。
6. 不要询问、复述或写入任何密码、Token、私钥等敏感信息；GitHub 认证与密钥迁移由我在本机完成。
7. 不要提交 build/、website/node_modules/、website/.next/、website/out/ 等生成物；不要擅自删除用户文件，涉及破坏性操作先向我确认。

工作方式：
- 从当前干净状态继续，先做只读检查确认环境（构建、测试、文档门禁、官网构建、gh run list），再按我的新任务修改；每次改动后运行相关检查并汇报具体命令与结果。
- 如需要发版，按 HANDOVER.md 第 8.3 节流程执行，完成后用 gh run list/watch 确认结果。
- 汇报请简洁说明改了什么、验证结果、是否已提交推送，以及仍存在的风险。
```

（提示词中的库数量以 `HANDOVER.md` 第 4 节与仓库实际统计为准：当前为 134 个官方库包；若后续增减请同步更新。）
