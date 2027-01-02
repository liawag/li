#!/usr/bin/env python3
# 中文：冷编译基准：对生成的 100 万行 li 源码分别运行 check 与 build，逐样本记录墙钟耗时与子进程峰值 RSS，输出 min/P50/P95/P99/max 并可选写 JSON。仅使用 Python 标准库。
# English: Cold-compile benchmark: run check and build on a generated 1M-line li source, record per-sample wall time and child peak RSS, print min/P50/P95/P99/max, and optionally write JSON. Uses only the Python standard library.
import argparse
import json
import os
import platform
import shutil
import statistics
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_cold_compile  # noqa: E402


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


def run_once(li_bin, cmd, src, out_path, work_dir):
    # 中文：在独立子进程中执行一次编译器命令，使用 wait4 获取该子进程的精确峰值 RSS，返回 (耗时秒, 峰值KB, 退出码, stderr)。
    # English: Run one compiler command in a separate child process, obtain that child's exact peak RSS via wait4, and return (seconds, peak_kb, exit_code, stderr).
    argv = [li_bin, cmd, src] if cmd == "check" else [li_bin, "build", "--no-cache", src, "-o", out_path]
    devnull = os.open(os.devnull, os.O_RDWR)
    err_file = tempfile.TemporaryFile()
    sys.stdout.flush()
    sys.stderr.flush()
    start = time.monotonic()
    pid = os.fork()
    if pid == 0:
        try:
            os.chdir(work_dir)
            os.dup2(devnull, 0)
            os.dup2(devnull, 1)
            os.dup2(err_file.fileno(), 2)
            os.execv(li_bin, argv)
        except OSError:
            os._exit(127)
        os._exit(127)
    _, status, usage = os.wait4(pid, 0)
    elapsed = time.monotonic() - start
    os.close(devnull)
    err_file.seek(0)
    stderr_text = err_file.read().decode("utf-8", "replace")
    err_file.close()
    if os.WIFEXITED(status):
        code = os.WEXITSTATUS(status)
    elif os.WIFSIGNALED(status):
        code = 128 + os.WTERMSIG(status)
    else:
        code = 1
    return elapsed, int(usage.ru_maxrss), code, stderr_text


def summarize(samples):
    # 中文：汇总样本耗时统计；无样本时返回 None。
    # English: Summarize timing statistics; return None when there are no samples.
    if not samples:
        return None
    ordered = sorted(samples)
    return {
        "count": len(ordered),
        "min_s": ordered[0],
        "p50_s": quantile(ordered, 0.50),
        "p95_s": quantile(ordered, 0.95),
        "p99_s": quantile(ordered, 0.99),
        "max_s": ordered[-1],
        "mean_s": statistics.mean(ordered),
    }


def main():
    parser = argparse.ArgumentParser(
        description="Cold-compile benchmark (measurement only; thresholds in docs/benchmarks) / 冷编译基准（仅测量；阈值见 docs/benchmarks）"
    )
    parser.add_argument("--samples", type=int, default=5, help="samples per command (default: 5) / 每个命令的样本数（默认 5）")
    parser.add_argument("--lines", type=int, default=1_000_000, help="generated source lines (default: 1000000) / 生成源码行数（默认 1000000）")
    parser.add_argument("--li-bin", default=os.environ.get("LI_BIN", os.path.join(HERE, "..", "build", "li")), help="li compiler executable / li 编译器可执行文件")
    parser.add_argument("--json-out", default="", help="write JSON report to this path / 将 JSON 报告写入该路径")
    args = parser.parse_args()
    if args.samples < 1:
        print("error: --samples must be >= 1", file=sys.stderr)
        return 2
    if args.lines < 10:
        print("error: --lines must be >= 10", file=sys.stderr)
        return 2
    li_bin = os.path.abspath(args.li_bin)
    if not os.path.isfile(li_bin) or not os.access(li_bin, os.X_OK):
        print("error: LI_BIN not executable: %s" % li_bin, file=sys.stderr)
        return 127

    version = ""
    try:
        import subprocess

        version = subprocess.run(
            [li_bin, "--version"], capture_output=True, text=True, check=False
        ).stdout.strip()
    except OSError:
        version = "unknown"

    report = {
        "schema": "li-cold-compile-bench-v1",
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
        "lines": args.lines,
        "samples_requested": args.samples,
        "commands": {"check": "li check <source>", "build": "li build --no-cache <source> -o <output>"},
        "results": {},
        "thresholds": "TBD in docs/benchmarks/README.md; this script records measurements only",
    }

    work = tempfile.mkdtemp(prefix="li-cold-")
    exit_code = 0
    try:
        src = os.path.join(work, "large.li")
        text = gen_cold_compile.generate(args.lines)
        with open(src, "w", encoding="utf-8") as handle:
            handle.write(text)
        report["source_bytes"] = os.path.getsize(src)
        report["source_lines"] = len(text.splitlines())
        print("source: %d lines, %d bytes" % (report["source_lines"], report["source_bytes"]))
        for cmd in ("check", "build"):
            rows = []
            for index in range(args.samples):
                out_path = os.path.join(work, "large-%d.bin" % index)
                elapsed, peak_kb, code, stderr_text = run_once(
                    li_bin, cmd, src, out_path, work
                )
                row = {
                    "sample": index + 1,
                    "seconds": elapsed,
                    "peak_rss_kb": peak_kb,
                    "exit_code": code,
                }
                rows.append(row)
                print(
                    "  %s sample %d: %.3fs peak=%dKB exit=%d"
                    % (cmd, index + 1, elapsed, peak_kb, code)
                )
                if code != 0:
                    exit_code = 1
                    print("error: %s failed: %s" % (cmd, stderr_text[-2000:]), file=sys.stderr)
                if os.path.exists(out_path):
                    os.remove(out_path)
                if code != 0:
                    break
            stats = summarize([row["seconds"] for row in rows])
            result = {"samples": rows, "stats": stats}
            if rows:
                result["peak_rss_kb"] = max(row["peak_rss_kb"] for row in rows)
            report["results"][cmd] = result
            if stats:
                print(
                    "%s: min=%.3fs p50=%.3fs p95=%.3fs p99=%.3fs max=%.3fs mean=%.3fs peak_rss=%dKB"
                    % (
                        cmd,
                        stats["min_s"],
                        stats["p50_s"],
                        stats["p95_s"],
                        stats["p99_s"],
                        stats["max_s"],
                        stats["mean_s"],
                        result.get("peak_rss_kb", 0),
                    )
                )
            if exit_code != 0:
                break
        if args.json_out:
            out_path = os.path.abspath(args.json_out)
            os.makedirs(os.path.dirname(out_path), exist_ok=True)
            with open(out_path, "w", encoding="utf-8") as handle:
                json.dump(report, handle, ensure_ascii=False, indent=2)
                handle.write("\n")
        print("thresholds: see docs/benchmarks/README.md (this script does not decide gate verdicts)")
    finally:
        shutil.rmtree(work, ignore_errors=True)
    return exit_code


if __name__ == "__main__":
    sys.exit(main())
