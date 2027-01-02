# 为 li 贡献

简体中文 | [English](CONTRIBUTING.md)

## 1. 开始之前

先阅读 [`docs/development/README.zh-CN.md`](docs/development/README.zh-CN.md) 了解构建与测试命令，[`docs/architecture/README.zh-CN.md`](docs/architecture/README.zh-CN.md) 了解模块映射，[`AGENTS.md`](AGENTS.md) 了解注释与文档约定。涉及行为变更时，阅读 [`docs/specification/`](docs/specification/README.zh-CN.md) 下的相关规范。

## 2. 开发环境

- C11 编译器（主要使用 Clang，Linux 上支持 GCC）、CMake 3.20 或更高版本、可选 Ninja。
- Python 3，用于仓库脚本与 Python 测试套件。
- Linux/macOS 上 `scripts/build.sh` 与 `tests/*.sh` 使用 POSIX shell；Windows 上 `install.ps1` 检查使用 PowerShell。
- 本地构建与测试不访问网络。

## 3. 构建与测试

```sh
./scripts/build.sh
```

或手动执行：

```sh
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

创建拉取请求前，运行与改动相关的检查：

```sh
ctest --test-dir build --output-on-failure
python3 scripts/check_docs.py
build/li bilingual-check --root .
build/li site --check
```

修改诊断、FFI、工具链或包管理时，还应运行 [`docs/development/README.zh-CN.md`](docs/development/README.zh-CN.md) 列出的专项套件。

## 4. 代码与文档约定

- 编译器与工具不引入外部运行时依赖；交付的生成路径不得依赖宿主 C 编译器、汇编器、链接器或虚拟机。
- C、li 与脚本中的源码注释同时使用中文与英文。
- 测试断言稳定错误码与结构化字段，不断言本地化消息文本。
- 文档为纯 Markdown，不带 YAML 元数据；同一目录内成对存放为 `README.md` + `README.zh-CN.md` 或 `<name>.en.md` + `<name>.zh-CN.md`，不使用 `README.en.md`。
- 两种语言在同一提交内修改，条款 ID、标题、链接、命令与数字保持一致。规范文档中不写进度叙述或阶段流水账。
- 数值声明必须注明机器、命令、样本与统计口径；未实测阈值标为 `TBD（缺少测量依据）`。
- 不使用营销式夸张措辞或空泛质量标签；陈述可观察行为与证据。

## 5. 提交与拉取请求

- 提交信息使用 `<area>: <summary> / <中文摘要>` 或一句清晰的祈使句；每次提交保持聚焦。
- 不提交构建产物、密钥、本地笔记或个人路径；不重写已推送的历史。
- 按 `.github/PULL_REQUEST_TEMPLATE.md` 填写变更说明、验证命令与结果；未运行的检查标为未验证。
- 修改规范或错误码的拉取请求必须同步更新两种语言版本、错误码注册表（如适用）与 `CHANGELOG.md`。
- 仓库未配置 CLA 或 DCO 签署要求；贡献者保留其改动的版权，并按仓库许可证授权（编译器与工具链为 Apache-2.0；库包在其清单中声明许可证）。

## 6. 问题报告

缺陷与功能请求使用 Issue 模板。安全问题按 [`SECURITY.zh-CN.md`](SECURITY.zh-CN.md) 私下报告。使用问题见 [`SUPPORT.zh-CN.md`](SUPPORT.zh-CN.md)。
