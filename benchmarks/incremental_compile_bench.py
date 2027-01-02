#!/usr/bin/env python3
# 中文：增量编译基准：先用一次冷构建与整图命中重建预热缓存，再做一次不计入统计的修改预热函数级缓存，随后对每次修改一个函数体常量执行至少 20 次重建，记录墙钟耗时、缓存复用状态与 P50/P95/P99。仅使用 Python 标准库。
# English: Incremental-compile benchmark: prime the cache with one cold build and an image-hit rebuild, perform one unmeasured modification to warm function-level cache entries, then rebuild at least 20 times with one function-body constant changed each time, recording wall time, cache reuse, and P50/P95/P99. Uses only the Python standard library.
import argparse
import json
import os
import platform
import re
import statistics
import subprocess
import sys
import tempfile
import time
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
GEN = REPO / "benchmarks" / "gen_cold_compile.py"


def quantile(ordered, fraction):
    # 中文：对已排序样本按线性插值计算分位数，位置为 (n - 1) * fraction。
    # English: Compute a quantile of sorted samples by linear interpolation at position (n - 1) * fraction.
    count = len(ordered)
    if count == 1:
        return ordered[0]
    position = (count - 1) * fraction
    lower = int(position // 1)
    upper = min(lower + 1, count - 1)
    weight = position - lower
    return ordered[lower] * (1.0 - weight) + ordered[upper] * weight


def summarize(values):
    # 中文：返回样本统计字典；空输入返回 None。
    # English: Return a sample-statistics dictionary; return None for empty input.
    if not values:
        return None
    ordered = sorted(values)
    return {
        "count": len(ordered),
        "min": ordered[0],
        "p50": quantile(ordered, 0.50),
        "p95": quantile(ordered, 0.95),
        "p99": quantile(ordered, 0.99),
        "max": ordered[-1],
        "mean": statistics.mean(ordered),
    }


def run(cmd, **kw):
    # 中文：执行子命令并捕获 stdout/stderr 文本。
    # English: Run a subcommand and capture stdout/stderr text.
    return subprocess.run(cmd, capture_output=True, text=True, **kw)


def cpu_model():
    # 中文：从 /proc/cpuinfo 读取 CPU 型号；读取失败时返回 unknown。
    # English: Read the CPU model from /proc/cpuinfo; return unknown when unavailable.
    try:
        with open("/proc/cpuinfo", "r", encoding="utf-8") as handle:
            for line in handle:
                if line.lower().startswith(("model name", "hardware", "processor")) and ":" in line:
                    value = line.split(":", 1)[1].strip()
                    if value and not value.isdigit():
                        return value
    except OSError:
        pass
    return "unknown"


def mem_total():
    # 中文：从 /proc/meminfo 读取 MemTotal 文本。
    # English: Read the MemTotal text from /proc/meminfo.
    try:
        with open("/proc/meminfo", "r", encoding="utf-8") as handle:
            for line in handle:
                if line.startswith("MemTotal:"):
                    return line.split(":", 1)[1].strip()
    except OSError:
        pass
    return "unknown"


def affinity_count():
    # 中文：返回当前进程允许的 CPU 集合大小；不支持时回退到 os.cpu_count()。
    # English: Return the size of the allowed CPU set for this process; fall back to os.cpu_count() when unsupported.
    try:
        return len(os.sched_getaffinity(0))
    except (AttributeError, OSError):
        return os.cpu_count() or 0


def parse_cache_line(stderr_text):
    # 中文：从 --progress 输出中解析缓存复用行，返回 (reused, total) 或 None。
    # English: Parse the cache reuse line from --progress output, returning (reused, total) or None.
    match = re.search(r"cache: (\d+)/(\d+) functions reused", stderr_text)
    if match is None:
        return None
    return int(match.group(1)), int(match.group(2))


def main():
    parser = argparse.ArgumentParser(
        description="Incremental-compile benchmark (measurement only; thresholds in docs/benchmarks) / 增量编译基准（仅测量；阈值见 docs/benchmarks）"
    )
    parser.add_argument("--samples", type=int, default=20, help="measured modifications (default: 20) / 计量的修改次数（默认 20）")
    parser.add_argument("--lines", type=int, default=60000, help="generated source lines (default: 60000) / 生成源码行数（默认 60000）")
    parser.add_argument("--li-bin", default=os.environ.get("LI_BIN", str(REPO / "build" / "li")), help="li compiler executable / li 编译器可执行文件")
    parser.add_argument("--json-out", default="", help="write JSON report to this path / 将 JSON 报告写入该路径")
    args = parser.parse_args()
    if args.samples < 1:
        print("error: --samples must be >= 1", file=sys.stderr)
        return 2
    if args.lines < 100:
        print("error: --lines must be >= 100", file=sys.stderr)
        return 2
    li_bin = os.path.abspath(args.li_bin)
    if not os.path.isfile(li_bin) or not os.access(li_bin, os.X_OK):
        print("error: LI_BIN not executable: %s" % li_bin, file=sys.stderr)
        return 127

    version = ""
    try:
        version = run([li_bin, "--version"]).stdout.strip()
    except OSError:
        version = "unknown"

    tmp = Path(tempfile.mkdtemp(prefix="li-incr-bench-"))
    src = tmp / "large.li"
    out = tmp / "large.bin"
    try:
        r = run(["python3", str(GEN), str(args.lines), str(src)])
        if r.returncode != 0:
            print("generator failed:", r.stderr, file=sys.stderr)
            return 2
        orig = src.read_text(encoding="utf-8")

        # 中文：预热缓存：首次冷建 + 一次整图命中重建，确认缓存路径可用。
        # English: prime the cache: one cold build plus one whole-image-hit rebuild to confirm the cache path works.
        t0 = time.perf_counter()
        r = run([li_bin, "build", str(src), "-o", str(out)])
        cold_s = time.perf_counter() - t0
        if r.returncode != 0:
            print("cold build failed:", r.stderr[-2000:], file=sys.stderr)
            return 2
        r = run([li_bin, "build", "--progress", str(src), "-o", str(out)])
        if r.returncode != 0 or "cache: image hit" not in r.stderr:
            print("image-hit rebuild failed:", r.stderr[-2000:], file=sys.stderr)
            return 2

        # 中文：一次不计入统计的修改，用于建立函数级缓存条目；实际测量从其后的 20 次修改开始。
        # English: one unmeasured modification to populate function-level cache entries; measurement starts from the following modifications.
        warm_index = args.samples + 1
        warm_target = "let a0: i32 = x + %d;" % warm_index
        warm_repl = "let a0: i32 = x + %d + 1000;" % warm_index
        warmup = None
        if warm_target in orig:
            src.write_text(orig.replace(warm_target, warm_repl, 1), encoding="utf-8")
            t0 = time.perf_counter()
            r = run([li_bin, "build", "--progress", str(src), "-o", str(out)])
            warm_ms = (time.perf_counter() - t0) * 1000.0
            if r.returncode != 0:
                print("cache warm-up build failed:", r.stderr[-2000:], file=sys.stderr)
                return 2
            parsed = parse_cache_line(r.stderr)
            warmup = {
                "target_function": warm_index,
                "elapsed_ms": warm_ms,
                "reused": parsed[0] if parsed else None,
                "total_functions": parsed[1] if parsed else None,
            }
        else:
            print(
                "warning: cache warm-up target not present (source too small); continuing without function-level warm-up",
                file=sys.stderr,
            )

        fn_count = None
        results = []
        for i in range(args.samples):
            target = "let a0: i32 = x + %d;" % i
            repl = "let a0: i32 = x + %d + 1000;" % i
            if target not in orig:
                print("modification target missing: %s" % target, file=sys.stderr)
                return 2
            src.write_text(orig.replace(target, repl, 1), encoding="utf-8")
            t0 = time.perf_counter()
            r = run([li_bin, "build", "--progress", str(src), "-o", str(out)])
            elapsed_ms = (time.perf_counter() - t0) * 1000.0
            if r.returncode != 0:
                print("incremental build failed:", r.stderr[-2000:], file=sys.stderr)
                return 2
            parsed = parse_cache_line(r.stderr)
            if parsed is None:
                print("no cache status line in: %s" % r.stderr[-500:], file=sys.stderr)
                return 2
            reused, total = parsed
            fn_count = total
            results.append(
                {
                    "sample": i + 1,
                    "target_function": i,
                    "elapsed_ms": elapsed_ms,
                    "reused": reused,
                    "total_functions": total,
                    "cache_hit_fraction": (reused / total) if total else 0.0,
                }
            )

        report = {
            "schema": "li-incremental-compile-bench-v1",
            "timestamp_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
            "environment": {
                "uname": platform.platform(),
                "kernel": platform.release(),
                "machine": platform.machine(),
                "cpu_model": cpu_model(),
                "logical_cpus": os.cpu_count(),
                "affinity_cpus": affinity_count(),
                "mem_total": mem_total(),
                "li_version": version,
                "python": platform.python_version(),
            },
            "project_lines": args.lines,
            "functions": fn_count,
            "cold_build_s": cold_s,
            "cache_warmup": warmup,
            "samples_requested": args.samples,
            "samples": results,
            "stats_ms": summarize([row["elapsed_ms"] for row in results]),
            "reuse_range": {
                "min": min(row["reused"] for row in results) if results else None,
                "max": max(row["reused"] for row in results) if results else None,
                "total_functions": fn_count,
            },
            "command": "li build --progress <source> -o <output> (fresh process per sample)",
            "thresholds": "see docs/benchmarks/README.md; this script records measurements only",
        }
        if args.json_out:
            json_path = os.path.abspath(args.json_out)
            os.makedirs(os.path.dirname(json_path), exist_ok=True)
            with open(json_path, "w", encoding="utf-8") as handle:
                json.dump(report, handle, ensure_ascii=False, indent=2)
                handle.write("\n")

        stats = report["stats_ms"]
        print("project: %d lines, %s functions, cold build %.3f s" % (args.lines, fn_count, cold_s))
        if warmup is not None:
            print(
                "cache warm-up (unmeasured): %.2f ms, cache: %s/%s reused"
                % (
                    warmup["elapsed_ms"],
                    warmup["reused"] if warmup["reused"] is not None else "?",
                    warmup["total_functions"] if warmup["total_functions"] is not None else "?",
                )
            )
        print("samples: %d modifications, same output path, fresh process each" % len(results))
        for row in results:
            print(
                "  %8.2f ms  cache: %d/%d reused"
                % (row["elapsed_ms"], row["reused"], row["total_functions"])
            )
        print(
            "P50 = %.2f ms, P95 = %.2f ms, P99 = %.2f ms, min = %.2f ms, max = %.2f ms, reused range %s-%s/%s"
            % (
                stats["p50"],
                stats["p95"],
                stats["p99"],
                stats["min"],
                stats["max"],
                report["reuse_range"]["min"],
                report["reuse_range"]["max"],
                fn_count,
            )
        )
        print("thresholds: see docs/benchmarks/README.md (this script does not decide gate verdicts)")
        return 0
    finally:
        import shutil

        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
