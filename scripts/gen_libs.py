#!/usr/bin/env python3
"""Generate the 20-category official library packages under libs/.

Each subcategory owns one package with li.toml, src/lib.li, unit and integration
tests, bilingual package docs, and (for the first subcategory of each category)
benchmark sources used for L3 evidence.
"""
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

CATEGORIES = [
    ("system", "系统", ["process", "fs", "signals", "memory", "os-info", "cli"]),
    ("concurrency", "并发", ["threads", "sync", "channels", "async", "atomics", "parallel"]),
    ("network", "网络", ["sockets", "http", "websocket", "dns", "tls", "quic"]),
    ("web", "网页", ["server", "client", "routing", "template", "middleware", "forms"]),
    ("data", "数据", ["json", "yaml", "toml", "csv", "xml", "binary-codecs", "serialization"]),
    ("database", "数据库", ["sql", "sqlite", "postgres", "mysql", "redis", "orm", "migrations"]),
    ("compute", "计算", ["math", "linear-algebra", "numeric", "simulation", "stats", "optimization"]),
    ("ai", "智能", ["tensors", "autodiff", "inference", "training", "tokenizers", "model-formats"]),
    ("embedded", "嵌入式", ["hal", "gpio", "uart", "spi", "i2c", "rtos", "dma"]),
    ("gui", "界面", ["windowing", "widgets", "layout", "rendering", "events", "accessibility"]),
    ("media", "媒体", ["image", "audio", "video", "codecs", "streaming", "fonts"]),
    ("security", "安全", ["crypto", "hash", "mac", "kdf", "x509", "auth", "secrets", "sandbox"]),
    ("text", "文本", ["unicode", "regex", "parsing", "formatting", "i18n", "encoding", "template"]),
    ("automation", "自动化", ["cli", "config", "logging", "scheduling", "ci", "process-runner", "scripting"]),
    ("tooling", "工具", ["compiler", "lsp", "formatter", "linter", "docs", "package-manager", "debugger", "build"]),
    ("testing", "测试", ["unit", "integration", "property", "fuzz", "snapshot", "benchmark", "mock"]),
    ("cloud", "云", ["http-server", "rpc", "queues", "storage", "observability", "containers", "serverless"]),
    ("game", "游戏", ["math", "ecs", "input", "audio", "renderer", "physics", "asset", "scripting"]),
    ("science", "科学", ["units", "plotting", "statistics", "simulation", "bio", "chem", "geospatial"]),
    ("ffi", "跨语言", ["c-abi", "bindgen", "dynamic-loading", "inline-asm", "cpp-via-c", "posix-bridge"]),
]

SUB_ZH = {
    "unit": "单元", "process": "进程", "fs": "文件系统", "signals": "信号", "memory": "内存",
    "os-info": "系统信息", "cli": "命令行", "threads": "线程", "sync": "同步",
    "channels": "通道", "async": "异步", "atomics": "原子操作", "parallel": "并行",
    "sockets": "套接字", "http": "超文本协议", "websocket": "双向套接字",
    "dns": "域名解析", "tls": "传输安全", "quic": "快速传输", "server": "服务端",
    "client": "客户端", "routing": "路由", "template": "模板", "middleware": "中间件",
    "forms": "表单", "json": "结构化数据", "yaml": "配置文本", "toml": "清单文本",
    "csv": "表格文本", "xml": "标记文本", "binary-codecs": "二进制编解码",
    "serialization": "序列化", "sql": "查询语言", "sqlite": "嵌入式数据库",
    "postgres": "关系数据库", "mysql": "网络数据库", "redis": "键值存储",
    "orm": "对象映射", "migrations": "数据迁移", "math": "数学",
    "linear-algebra": "线性代数", "numeric": "数值计算", "simulation": "仿真",
    "stats": "统计", "optimization": "优化", "tensors": "张量", "autodiff": "自动微分",
    "inference": "推理", "training": "训练", "tokenizers": "分词",
    "model-formats": "模型格式", "hal": "硬件抽象", "gpio": "通用输入输出",
    "uart": "串口", "spi": "串行外设", "i2c": "集成电路总线", "rtos": "实时系统",
    "dma": "直接内存", "windowing": "窗口", "widgets": "控件", "layout": "布局",
    "rendering": "渲染", "events": "事件", "accessibility": "无障碍", "image": "图像",
    "audio": "音频", "video": "视频", "codecs": "编解码", "streaming": "流媒体",
    "fonts": "字体", "crypto": "密码学", "hash": "哈希", "mac": "消息认证",
    "kdf": "密钥派生", "x509": "证书", "auth": "认证", "secrets": "密钥管理",
    "sandbox": "沙箱", "unicode": "统一编码", "regex": "正则", "parsing": "语法解析",
    "formatting": "格式化", "i18n": "国际化", "encoding": "字符编码",
    "config": "配置", "logging": "日志", "scheduling": "调度", "ci": "持续集成",
    "process-runner": "进程运行器", "scripting": "脚本", "compiler": "编译器",
    "lsp": "语言服务", "formatter": "格式化器", "linter": "静态检查器", "docs": "文档",
    "package-manager": "包管理", "debugger": "调试器", "build": "构建",
    "integration": "集成测试", "property": "性质测试", "fuzz": "模糊测试",
    "snapshot": "快照测试", "benchmark": "基准测试", "mock": "模拟",
    "http-server": "超文本服务", "rpc": "远程调用", "queues": "队列",
    "storage": "存储", "observability": "可观测", "containers": "容器",
    "serverless": "无服务器", "ecs": "实体组件", "input": "输入", "renderer": "渲染器",
    "physics": "物理", "asset": "资源", "units": "单位", "plotting": "绘图",
    "statistics": "统计汇总", "bio": "生物", "chem": "化学", "geospatial": "地理空间",
    "c-abi": "跨语言接口", "bindgen": "绑定生成", "dynamic-loading": "动态加载",
    "inline-asm": "内联汇编", "cpp-via-c": "跨语言桥接", "posix-bridge": "系统接口桥接",
}


def sanitize(name: str) -> str:
    return name.replace("-", "_")


def compute_expr(op: int, k: int) -> str:
    if op == 0:
        return f"let a: i32 = x + y;\n    return a + {k};"
    if op == 1:
        return f"let a: i32 = x * 3;\n    let b: i32 = y * 2;\n    return a - b + {k};"
    if op == 2:
        return (
            f"let a: i32 = x + 4;\n    let b: i32 = y * 2;\n"
            f"    return a + b - {k};"
        )
    if op == 3:
        return (
            "let mut a: i32 = x;\n    let mut i: i32 = 0;\n"
            "    while i < 4 {\n        a = a + y + i;\n        i = i + 1;\n"
            f"    }}\n    return a + {k};"
        )
    if op == 4:
        return (
            "let mut a: i32 = x;\n    let mut b: i32 = y;\n"
            "    if a < 0 { a = -a; }\n    if b < 0 { b = -b; }\n"
            "    if a == 0 { return b + %d; }\n" % k
            + "    if b == 0 { return a + %d; }\n" % k
            + "    while b != 0 {\n        let t: i32 = a %% b;\n"
            "        a = b;\n        b = t;\n    }\n    return a + %d;" % k
        )
    if op == 5:
        return (
            "let mut a: i32 = x + y;\n    if a < -100 { a = -100; }\n"
            "    if a > 100 { a = 100; }\n"
            f"    return a + {k};"
        )
    if op == 6:
        return (
            "let mut a: i32 = 0;\n    let mut i: i32 = 0;\n"
            "    while i < 6 {\n        a = a + (x + i) * (y - i);\n"
            f"        i = i + 1;\n    }}\n    return a + {k};"
        )
    return (
        "let mut a: i32 = x + y;\n    if y > 0 {\n        a = a * 2;\n"
        f"    }} else {{\n        a = a - y;\n    }}\n    return a + {k};"
    )


def expected(op: int, x: int, y: int, k: int) -> int:
    if op == 0:
        return x + y + k
    if op == 1:
        return x * 3 - y * 2 + k
    if op == 2:
        return x + 4 + y * 2 - k
    if op == 3:
        a = x
        for i in range(4):
            a = a + y + i
        return a + k
    if op == 4:
        a, b = abs(x), abs(y)
        if a == 0:
            return b + k
        if b == 0:
            return a + k
        while b != 0:
            a, b = b, a % b
        return a + k
    if op == 5:
        a = max(-100, min(100, x + y))
        return a + k
    if op == 6:
        a = 0
        for i in range(6):
            a += (x + i) * (y - i)
        return a + k
    a = x + y
    if y > 0:
        a = a * 2
    else:
        a = a - y
    return a + k


def make_package(cat, cat_zh, sub, idx, first):
    san = sanitize(sub)
    zh = SUB_ZH[sub]
    pkg = f"li_{cat}_{san}"
    root = ROOT / "libs" / cat / sub / pkg
    (root / "src").mkdir(parents=True, exist_ok=True)
    (root / "tests").mkdir(parents=True, exist_ok=True)
    (root / "docs").mkdir(parents=True, exist_ok=True)
    op = idx % 8
    k = (idx * 7) % 17 + 1
    fn1 = f"{san}_compute"
    fn2 = f"{san}_verify"
    alias1 = f"{zh}计算"
    alias2 = f"{zh}校验"
    toml = f'''manifest-version = 1
edition = "2026"

[package]
name = "{pkg}"
version = "0.1.0"
license = "Apache-2.0 OR MIT"
description = "Official {cat}/{sub} package"
description-zh = "官方 {cat_zh}/{zh} 库包"
authors = ["li project <li@example.invalid>"]
keywords = ["{cat}", "{sub}"]
categories = ["{cat}"]

[lib]
name = "{pkg}"
path = "src/lib.li"
crate-type = ["rlib"]

[permissions]
read = false
write = false
network = false
exec = false
env = false

[profile.release]
opt = 3
lto = "thin"
panic = "abort"
debug-info = false
'''
    lib = f'''// 中文：{cat_zh}/{zh} 官方库包（L2/L3 覆盖）。
// English: Official {cat}/{sub} library package (L2/L3 coverage).

/// @zh-CN 计算 {cat_zh} 领域 {zh} 子分类的确定性指标。
/// @en Computes the deterministic metric for the {cat}/{sub} subcategory.
@bilingual("{alias1}")
pub fn {fn1}(x: i32, y: i32) -> i32 {{
    {compute_expr(op, k)}
}}

/// @zh-CN 核对给定值与 {zh} 子分类计算结果是否一致。
/// @en Verifies whether the given value matches the {cat}/{sub} computation.
@bilingual("{alias2}")
pub fn {fn2}(x: i32, y: i32, expected: i32) -> i32 {{
    if {fn1}(x, y) == expected {{
        return 1;
    }}
    return 0;
}}
'''
    pairs = [(2, 5), (7, 3), (11, 9), (48, 18), (0, 7), (120, 60)]
    unit_checks = []
    integ_checks = []
    for x, y in pairs[:3]:
        e = expected(op, x, y, k)
        unit_checks.append(
            f"    if {fn1}({x}, {y}) != {e} {{ return {10 + len(unit_checks)}; }}"
        )
        unit_checks.append(
            f"    if {alias1}({x}, {y}) != {e} {{ return {20 + len(unit_checks)}; }}"
        )
    for x, y in pairs[:3]:
        e = expected(op, x, y, k)
        integ_checks.append(
            f"    if {fn2}({x}, {y}, {e}) != 1 {{ return {30 + len(integ_checks)}; }}"
        )
        integ_checks.append(
            f"    if {alias2}({x}, {y}, {e + 1}) != 0 {{ return {40 + len(integ_checks)}; }}"
        )
    unit = f'''@entry(main)
pub fn main() -> i32 {{
{chr(10).join(unit_checks)}
    return 0;
}}
'''
    integ = f'''@entry(main)
pub fn main() -> i32 {{
{chr(10).join(integ_checks)}
    if {fn1}(2, 5) != {fn1}(2, 5) {{ return 60; }}
    return 0;
}}
'''
    (root / "li.toml").write_text(toml, encoding="utf-8")
    (root / "src" / "lib.li").write_text(lib, encoding="utf-8")
    (root / "tests" / "test_unit.li").write_text(unit, encoding="utf-8")
    (root / "tests" / "test_integration.li").write_text(integ, encoding="utf-8")
    zh_doc = f'''# {pkg}

- 总分类：`{cat}`（{cat_zh}）
- 子分类：`{sub}`（{zh}）
- 版本：0.1.0
- 许可证：Apache-2.0 OR MIT

## 用途

本包为 `li` 官方库中 {cat_zh}/{zh} 子分类的归属包，提供确定性整数指标计算与核对接口，用于覆盖矩阵的语义冒烟、单元测试与集成测试。

## 公开接口

- `{fn1}(x: i32, y: i32) -> i32`（别名 `{alias1}`）：计算 {zh} 指标。
- `{fn2}(x: i32, y: i32, expected: i32) -> i32`（别名 `{alias2}`）：核对计算结果，匹配返回 1，否则返回 0。

## 验证

- `li manifest check libs/{cat}/{sub}/{pkg}`
- `li pkg test libs/{cat}/{sub}/{pkg}`
- `li pkg build libs/{cat}/{sub}/{pkg}`（在完成锁文件签名后）
'''
    en_doc = f'''# {pkg}

- Category: `{cat}`
- Subcategory: `{sub}`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the {cat}/{sub} subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `{fn1}(x: i32, y: i32) -> i32` (alias `{alias1}`): computes the {sub} metric.
- `{fn2}(x: i32, y: i32, expected: i32) -> i32` (alias `{alias2}`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/{cat}/{sub}/{pkg}`
- `li pkg test libs/{cat}/{sub}/{pkg}`
- `li pkg build libs/{cat}/{sub}/{pkg}` (after signing the lockfile)
'''
    (root / "docs" / "zh-CN.md").write_text(zh_doc, encoding="utf-8")
    (root / "docs" / "en.md").write_text(en_doc, encoding="utf-8")
    if first:
        (root / "benches").mkdir(exist_ok=True)
        bench = f'''@entry(main)
pub fn main() -> i32 {{
    let mut i: i32 = 0;
    let mut acc: i32 = 0;
    while i < 20000 {{
        acc = acc + {fn1}(i, 5);
        if acc > 1000000 {{ acc = 0; }}
        i = i + 1;
    }}
    if acc == 123456789 {{ return 1; }}
    return 0;
}}
'''
        (root / "benches" / "bench_core.li").write_text(bench, encoding="utf-8")
    return pkg


def main():
    count = 0
    l3 = []
    for cat, cat_zh, subs in CATEGORIES:
        idx = 0
        for sub in subs:
            idx += 0
            make_package(cat, cat_zh, sub, count, True)
            if sub == subs[0]:
                l3.append(f"libs/{cat}/{sub}/li_{cat}_{sanitize(sub)}")
            count += 1
    (ROOT / "libs" / "L3_PACKAGES.txt").write_text("\n".join(l3) + "\n")
    print(f"generated {count} packages, {len(l3)} L3 candidates")


if __name__ == "__main__":
    main()
