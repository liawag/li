# 开发指南

简体中文 | [English](README.md)

## 1. 环境与构建

编译器与工具以 C11 编写。主要宿主构建使用 Clang 与 CMake；Linux 上同样支持 GCC。

| 依赖 | 说明 |
|---|---|
| C 编译器 | 支持 C11 的 Clang 或 GCC；Windows 使用 ClangCL |
| CMake | 3.20 或更高 |
| Ninja | 可选生成器；发布工作流使用 Ninja |
| Python 3 | 仓库脚本与 Python 测试套件使用 |
| POSIX shell | Linux/macOS 上的 `scripts/build.sh` 与 `tests/*.sh` 使用 |
| PowerShell | Windows 上的 `install.ps1` 检查使用 |

```sh
./scripts/build.sh
```

`scripts/build.sh` 使用 `CC`（默认 `clang`）、构建类型 `CMAKE_BUILD_TYPE`（默认 `RelWithDebInfo`）与构建目录 `BUILD_DIR`（默认 `build`）完成配置、构建和 CTest。等价的手动命令：

```sh
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

构建产物包括 `li`、独立工具 `li-fmt`/`li-lint`/`li-doc`/`li-lsp`/`li-dap`，以及仅用于测试的解释器 `li_interp`。

## 2. 测试套件

| 命令 | 覆盖范围 |
|---|---|
| `ctest --test-dir <build> --output-on-failure` | C 单元测试、密码学向量、诊断与端到端套件、FFI、交叉目标、工具、包管理、分配失败注入 |
| `sh tests/run_tests.sh` | 原生 ELF 端到端用例与诊断反例 |
| `sh tests/run_ffi_tests.sh` | FFI 边界、C 兼容运行时、C ABI 向量 |
| `sh tests/run_native_smoke.sh` | 原生冒烟用例 |
| `sh tests/run_smoke.sh` | 解释器语义冒烟用例 |
| `sh tests/run_diagnostics.sh` | 负向诊断夹具 |
| `LI_BIN=<build>/li python3 tests/run_tools_tests.py` | `fmt`、`lint`、`doc`、LSP、DAP、沙箱、双语检查与独立工具 |
| `LI_BIN=<build>/li python3 tests/run_pkg_tests.py` | 清单、锁文件、签名、包构建/发布/安装、审计、站点与官方包 |
| `python3 tests/run_cross_tests.py` | 交叉目标对象与可执行文件格式检查 |
| `LI_BIN=<build>/li python3 tests/run_benchmark_tests.py` | 基准脚本：计时/报告逻辑、冷编译/增量编译基准与运行套件冒烟 |

非 Linux 宿主上部分 ELF 执行用例由测试脚本跳过；发布工作流在原生 Linux x86_64 上运行完整套件。

## 3. 文档检查

```sh
python3 scripts/check_docs.py
<build>/li bilingual-check --root .
<build>/li site --check
```

`check_docs.py` 检查文档配对、相对链接、标题层级一致性、措辞限制与错误码登记。`bilingual-check` 检查仓库文档配对、关键字表、诊断注册表、CLI 帮助与公开 API 文档注释。修改文档前运行全部三项检查。

修改官网时还需构建并校验静态导出：

```sh
cd website
pnpm install --frozen-lockfile
pnpm build
pnpm verify
pnpm typecheck
```

`pnpm build` 将英文与中文路由静态导出到 `website/out/`；`pnpm verify` 检查页面语言属性、主题引导脚本、站内链接、双语路由配对，以及不残留原始 Markdown 链接。见 [`website/README.zh-CN.md`](../../website/README.zh-CN.md)。

## 4. 调试

- 开启断言的调试构建：`cmake -S . -B build/debug -DCMAKE_BUILD_TYPE=Debug`。
- 通过编译选项创建 sanitizer 构建，例如 `-DCMAKE_C_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"`，需使用提供对应运行时的 GCC 或 Clang。
- 仅测试用途的工具：`li_interp` 运行语义冒烟输入；`li lex`、`li ast`、`li ir` 输出编译阶段结果；`li check --tokens` 打印记号流。
- `li dap` 与 `li lsp` 通过标准输入/输出使用 JSON-RPC；消息格式见[语言规范](../specification/language/README.zh-CN.md)与工具测试。

## 5. CI 与发布

- `.github/workflows/ci.yml` 在推送到 `main` 和拉取请求时运行：安装脚本语法检查、`scripts/check_docs.py`、原生 Linux x86_64 Clang 构建与 CTest，以及独立的 `website` 任务：用 `pnpm` 安装并运行 `pnpm build` 与 `pnpm verify`。
- `.github/workflows/release.yml` 在 `v*` 标签或手动指定已有标签时运行：构建原生 Linux x86_64，交叉构建其余 Linux、Windows、Android 与 macOS 宿主目标，生成 `SHA256SUMS` 并发布 GitHub Release。
- 版本遵循语义化版本（`MAJOR.MINOR.PATCH`），标签为 `v<版本>`。发布门禁与证据规则见[门禁](gates.zh-CN.md)。

## 6. 变更流程

1. 创建分支，保持变更聚焦。
2. 行为或契约变化时，在同一变更中更新代码、测试与成对的中英文文档。
3. 运行相关测试与全部文档检查。
4. 按仓库模板创建拉取请求，写明验证命令与结果。
5. 发布前按[门禁](gates.zh-CN.md)核对，更新 `CHANGELOG.md`，打 `v<版本>` 标签，由发布工作流生成并发布归档。

## 7. 贡献规则

- 用户可见文档与源码注释均需双语；注释与命名约定见 [CONTRIBUTING.zh-CN.md](../../CONTRIBUTING.zh-CN.md) §4。
- 交付的生成路径不得依赖系统 C 编译器、汇编器、链接器或虚拟机。
- 测试断言稳定错误码与结构化字段，不断言本地化消息措辞。
- 未实测数字不作为阈值；标为 `TBD（缺少测量依据）` 并说明缺少的测量。
