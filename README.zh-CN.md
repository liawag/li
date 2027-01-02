# li

简体中文 | [English](README.md)

li 是一个面向静态类型双语编程语言的自研编译器与工具链。它直接生成原生可执行文件，不使用虚拟机；词法器、语法器、语义检查器、IR、优化器、原生后端、目标格式、静态链接器、运行时与包管理工具均以 C11 在本仓库内实现。

仓库：[GitHub](https://github.com/liawag/li) · 镜像：[Gitea](https://gitea.com/liawag/li) · [Codeberg](https://codeberg.org/liawag/li)

官网：<https://liawag.github.io/li/>

文档：[docs/README.zh-CN.md](docs/README.zh-CN.md) · 官网源码：[website/](website/)

## 当前状态

当前发布版本：**1.6.3**。

> **实现边界。** 编译器实现了语言规范的一个子集。当前编译器在 x86_64 Linux 上支持 `i32`/`bool`/`()`/`f32`/`f64`，其中 `f32`/`f64` 支持算术、比较、参数与返回值；同时支持函数、`let`/`if`/`while`/`return`、模块、FFI 声明、结构体（含嵌套结构体，叶子为标量；支持局部变量、结构体字面量、字段读写），以及定长标量数组（局部数组字面量与动态下标读写）。结构体参数/返回值、字符串与泛型已在规范中定义但尚未实现。准确范围见[当前实现边界](docs/architecture/README.zh-CN.md#6-当前实现边界)。

仓库包含编译器与 CLI（`li`）、独立工具（`li-fmt`、`li-lint`、`li-doc`、`li-lsp`、`li-dap`）、x86_64/aarch64/riscv64/armv7/thumbv7em 原生后端、LIOBJ1 目标格式与静态链接器、C/POSIX 兼容运行时、能力沙箱、清单/锁文件/包管理，以及 `libs/` 下的官方库树。

## 安装

### 从发布归档安装

安装脚本下载 GitHub Release 归档，校验 SHA-256 后安装到用户主目录，不需要 sudo。`--version` 在 Linux 上指定发布标签或语义化版本（Windows 为 `-Version`）：

```sh
curl -fsSL https://raw.githubusercontent.com/liawag/li/main/install.sh | sh
```

```powershell
irm https://raw.githubusercontent.com/liawag/li/main/install.ps1 -OutFile install.ps1
.\install.ps1
```

Linux 与 macOS 安装到 `~/.li/versions/<tag>`，启动器为 `~/.li/bin/li`；Windows 安装到 `%USERPROFILE%\.li\versions\<tag>`。

### 从源码构建

编译器主体为 C11，主要构建方式为 Clang + CMake（Linux 同样支持 GCC）。构建需要 Clang 或 GCC、CMake 3.20 或更高版本、Python 3 与 POSIX shell。

```sh
git clone https://github.com/liawag/li.git
cd li
./scripts/build.sh
./build/li --version
```

`scripts/build.sh` 完成配置、构建并运行 CTest 套件。显式构建命令：

```sh
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## 快速开始

创建源码文件、构建原生可执行文件并运行：

```sh
cat > hello.li <<'EOF'
@entry(main)
pub fn main() -> i32 {
    return 42;
}
EOF
li build hello.li -o hello
./hello
echo $?
```

同一程序的中文关键字写法：

```li
@entry(main)
公开 函 主() -> i32 {
    返回 42;
}
```

程序退出码为 `42`。`li check hello.li` 只运行前端与语义检查，不生成二进制。关键字的中英文写法映射到同一 token 种类；完整中文关键字表与示例见[语言指南](docs/guide/README.zh-CN.md)。支持范围见[开发指南](docs/development/README.zh-CN.md)与[语言规范](docs/specification/language/README.zh-CN.md)。

## 仓库结构

| 路径 | 内容 |
|---|---|
| `src/`、`include/` | C11 编译器、工具、链接器、运行时与 CLI |
| `tests/` | C 单元测试、端到端套件、诊断、FFI、包管理与基准测试 |
| `libs/` | 官方包树，带双语文档与包测试 |
| `benchmarks/` | 基准源码、运行脚本与实测归档 |
| `docs/` | 双语规范、架构、开发、基准、ADR 与术语表文档 |
| `website/` | Next.js 文档官网，包含英文与中文路由 |
| `scripts/` | 文档检查、构建辅助与包生成脚本 |

## 文档

| 文档 | 内容 |
|---|---|
| [文档总览](docs/README.zh-CN.md) | 文档树导航与阅读顺序 |
| [架构](docs/architecture/README.zh-CN.md) | 编译管线、模块映射、ABI 引用与实现边界 |
| [语言规范](docs/specification/language/README.zh-CN.md) | 词法、语法、类型、内存、并发、错误、FFI 与模块规范 |
| [开发指南](docs/development/README.zh-CN.md) | 构建、测试、调试、CI、发布与门禁流程 |
| [基准](docs/benchmarks/README.zh-CN.md) | 基准环境、测量方法与阈值 |
| [官网](https://liawag.github.io/li/) | 在线文档网站：默认英文、中文路由、浅色与深色主题 |
| [官网源码](website/README.zh-CN.md) | Next.js 官网源码与构建说明 |

仓库文档均以英文与简体中文成对维护，官网从同一份文档源渲染两种语言。

## 社区与支持

- 通过 GitHub Issues 与仓库模板报告缺陷和提出功能请求；提交内容见 [SUPPORT.zh-CN.md](SUPPORT.zh-CN.md)。
- 通过 GitHub Security Advisories 私下报告安全漏洞；见 [SECURITY.zh-CN.md](SECURITY.zh-CN.md)。
- 发布历史与破坏性变更见[变更日志](CHANGELOG.zh-CN.md)。

## 贡献

贡献流程、双语文档规则与合并请求前的检查见 [CONTRIBUTING.zh-CN.md](CONTRIBUTING.zh-CN.md)。文档变更必须在同一提交中同步更新成对的英文与中文文件。

## 许可证

Apache-2.0，见 [`LICENSE`](LICENSE)。`libs/` 下的官方库同样采用 Apache-2.0。
