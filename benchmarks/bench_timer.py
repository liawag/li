#!/usr/bin/env python3
# 中文：基准计时与报告辅助脚本；仅使用 Python 标准库，提供 time 与 report 两个子命令。
# English: Benchmark timing and reporting helper; uses only the Python standard library and provides time and report subcommands.
import argparse
import csv
import math
import os
import statistics
import subprocess
import sys
import time


def run_once(argv, expected):
    # 中文：执行一次目标进程，以墙钟测量耗时并核对退出码；无法启动或退出码不匹配时抛出异常。
    # English: Execute the target process once, measure wall-clock elapsed time, and verify the exit code; raise on launch failure or mismatch.
    start = time.perf_counter()
    try:
        proc = subprocess.run(
            argv,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            check=False,
        )
    except OSError as exc:
        raise RuntimeError("cannot execute %r: %s" % (argv, exc))
    elapsed = time.perf_counter() - start
    if proc.returncode != expected:
        raise RuntimeError(
            "exit status %d, expected %d for %r"
            % (proc.returncode, expected, argv)
        )
    return elapsed


def quantile(ordered, fraction):
    # 中文：对已排序样本按线性插值计算分位数，位置为 (n - 1) * fraction。
    # English: Compute a quantile of sorted samples by linear interpolation at position (n - 1) * fraction.
    count = len(ordered)
    if count == 1:
        return ordered[0]
    position = (count - 1) * fraction
    lower = int(math.floor(position))
    upper = int(math.ceil(position))
    if lower == upper:
        return ordered[lower]
    weight = position - lower
    return ordered[lower] * (1.0 - weight) + ordered[upper] * weight


def kept_indices(samples):
    # 中文：使用 Tukey IQR 围栏 [Q1 - 1.5*IQR, Q3 + 1.5*IQR] 识别离群样本；样本少于 4 个或 IQR 为 0 时不剔除，返回保留样本的下标。
    # English: Identify outliers using Tukey IQR fences [Q1 - 1.5*IQR, Q3 + 1.5*IQR]; keep all samples when fewer than 4 samples or IQR is 0, and return kept indices.
    count = len(samples)
    if count < 4:
        return list(range(count))
    ordered = sorted(samples)
    q1 = quantile(ordered, 0.25)
    q3 = quantile(ordered, 0.75)
    iqr = q3 - q1
    if iqr <= 0.0:
        return list(range(count))
    low = q1 - 1.5 * iqr
    high = q3 + 1.5 * iqr
    kept = [index for index, value in enumerate(samples) if low <= value <= high]
    if not kept:
        return list(range(count))
    return kept


def cmd_time(args):
    # 中文：先执行预热，再采样并保留全部原始数据（含是否保留标记），按 Tukey IQR 规则剔除离群样本后输出 min/p50/p95/p99/mean、保留数与剔除数；每次执行都核对期望退出码。
    # English: Run warmups, collect samples while retaining all raw data with keep flags, then remove outliers per Tukey IQR and print min/p50/p95/p99/mean plus kept and outlier counts; every run verifies the expected exit code.
    if args.samples < 1:
        print("error: --samples must be >= 1", file=sys.stderr)
        return 2
    if args.warmups < 0:
        print("error: --warmups must be >= 0", file=sys.stderr)
        return 2
    argv = ([args.wrap] if args.wrap else []) + list(args.command)
    try:
        for _ in range(args.warmups):
            run_once(argv, args.expected)
        raw_samples = []
        for _ in range(args.samples):
            raw_samples.append(run_once(argv, args.expected))
    except RuntimeError as exc:
        print("error: %s: %s" % (args.label, exc), file=sys.stderr)
        return 1

    kept = kept_indices(raw_samples)
    kept_set = set(kept)
    kept_samples = sorted(raw_samples[index] for index in kept)
    outlier_count = len(raw_samples) - len(kept_samples)

    raw_path = os.path.abspath(args.raw)
    os.makedirs(os.path.dirname(raw_path), exist_ok=True)
    with open(raw_path, "w", encoding="utf-8", newline="") as f:
        f.write("sample\tseconds\tkept\n")
        for index, seconds in enumerate(raw_samples):
            f.write(
                "%d\t%.12f\t%d\n"
                % (index, seconds, 1 if index in kept_set else 0)
            )

    minimum = kept_samples[0]
    p50 = quantile(kept_samples, 0.50)
    p95 = quantile(kept_samples, 0.95)
    p99 = quantile(kept_samples, 0.99)
    mean = sum(kept_samples) / len(kept_samples)
    print(
        "%.9f %.9f %.9f %.9f %.9f %d %d"
        % (minimum, p50, p95, p99, mean, len(kept_samples), outlier_count)
    )
    return 0


def read_results(path):
    # 中文：读取 results.tsv 并校验必需列、内核/实现名称、退出码范围与重复行。
    # English: Read results.tsv and validate required columns, kernel/impl names, exit-code range, and duplicate rows.
    order = []
    by_kernel = {}
    allowed = ("li", "c", "c_native", "rust")
    required = [
        "kernel",
        "impl",
        "expected",
        "samples",
        "p50_s",
        "p95_s",
        "p99_s",
        "raw_data",
    ]
    with open(path, "r", encoding="utf-8", newline="") as f:
        reader = csv.DictReader(f, delimiter="\t")
        if reader.fieldnames is None or any(
            name not in reader.fieldnames for name in required
        ):
            raise ValueError("malformed results header")
        for row in reader:
            kernel = row["kernel"]
            impl = row["impl"]
            if not kernel or not impl:
                raise ValueError("empty kernel or impl name")
            if impl not in allowed:
                raise ValueError("unexpected impl %r for kernel %s" % (impl, kernel))
            try:
                expected_value = int(row["expected"])
                sample_count = int(row["samples"])
            except (TypeError, ValueError):
                raise ValueError("invalid expected/samples for kernel %s" % kernel)
            if expected_value < 0 or expected_value > 255:
                raise ValueError(
                    "expected exit status out of range for kernel %s: %d"
                    % (kernel, expected_value)
                )
            if sample_count < 1:
                raise ValueError(
                    "invalid samples for kernel %s: %s" % (kernel, row["samples"])
                )
            if kernel not in by_kernel:
                order.append(kernel)
                by_kernel[kernel] = {}
            if impl in by_kernel[kernel]:
                raise ValueError("duplicate %s row for kernel %s" % (impl, kernel))
            by_kernel[kernel][impl] = row
    return order, by_kernel


def positive_float(row, key, kernel):
    # 中文：解析并校验结果行中的正浮点耗时字段。
    # English: Parse and validate a positive floating-point timing field in a result row.
    try:
        value = float(row[key])
    except (KeyError, TypeError, ValueError):
        raise ValueError("invalid %s for kernel %s" % (key, kernel))
    if not math.isfinite(value) or value <= 0.0:
        raise ValueError("non-positive %s for kernel %s" % (key, kernel))
    return value


def cmd_report(args):
    # 中文：读取 results.tsv，按内核配对 li 与 C/Rust/C -march=native 的 P50，计算比值（对方/li，>1 表示 li 更快）与几何平均，并在执行器不同时提示不可做性能比较。
    # English: Read results.tsv, pair li with C/Rust/C -march=native P50 per kernel, compute ratios (reference/li, >1 means li faster) and geometric means, and warn when runners differ so ratios are not performance-comparable.
    try:
        order, by_kernel = read_results(args.results)
    except (OSError, ValueError) as exc:
        print("error: %s" % exc, file=sys.stderr)
        return 2
    if not order:
        print("error: no result rows", file=sys.stderr)
        return 2

    comparisons = []
    c_ratios = []
    rust_ratios = []
    runner_mismatch = False
    missing_rust = []
    for kernel in order:
        pair = by_kernel[kernel]
        if "li" not in pair or "c" not in pair:
            print(
                "error: kernel %s needs both li and c results" % kernel,
                file=sys.stderr,
            )
            return 1
        li_row = pair["li"]
        c_row = pair["c"]
        expected = int(li_row["expected"])
        for impl in ("c", "rust", "c_native"):
            if impl in pair and int(pair[impl]["expected"]) != expected:
                print(
                    "error: expected exit status mismatch for kernel %s (%s)"
                    % (kernel, impl),
                    file=sys.stderr,
                )
                return 2
        try:
            li_p50 = positive_float(li_row, "p50_s", kernel)
            li_p95 = positive_float(li_row, "p95_s", kernel)
            c_p50 = positive_float(c_row, "p50_s", kernel)
            rust_p50 = None
            if "rust" in pair:
                rust_p50 = positive_float(pair["rust"], "p50_s", kernel)
            else:
                missing_rust.append(kernel)
            c_native_p50 = None
            if "c_native" in pair:
                c_native_p50 = positive_float(pair["c_native"], "p50_s", kernel)
        except ValueError as exc:
            print("error: %s" % exc, file=sys.stderr)
            return 2
        li_runner = li_row.get("runner", "unknown")
        c_runner = c_row.get("runner", "unknown")
        if li_runner != c_runner:
            runner_mismatch = True
        ratio_c = c_p50 / li_p50
        c_ratios.append(ratio_c)
        ratio_rust = None
        if rust_p50 is not None:
            rust_runner = pair["rust"].get("runner", "unknown")
            if li_runner != rust_runner:
                runner_mismatch = True
            ratio_rust = rust_p50 / li_p50
            rust_ratios.append(ratio_rust)
        ratio_c_native = None
        if c_native_p50 is not None:
            ratio_c_native = c_native_p50 / c_p50
        comparisons.append(
            {
                "kernel": kernel,
                "li_p50_s": li_p50,
                "li_p95_s": li_p95,
                "c_p50_s": c_p50,
                "rust_p50_s": rust_p50,
                "c_native_p50_s": c_native_p50,
                "ratio_c_over_li": ratio_c,
                "ratio_rust_over_li": ratio_rust,
                "ratio_c_native_over_c": ratio_c_native,
                "samples": li_row["samples"],
                "outliers_li": li_row.get("outliers", ""),
                "outliers_c": c_row.get("outliers", ""),
                "outliers_rust": pair["rust"].get("outliers", "")
                if "rust" in pair
                else "",
                "li_runner": li_runner,
                "c_runner": c_runner,
                "rust_runner": pair["rust"].get("runner", "")
                if "rust" in pair
                else "",
                "li_raw": li_row["raw_data"],
                "c_raw": c_row["raw_data"],
                "rust_raw": pair["rust"]["raw_data"] if "rust" in pair else "",
            }
        )

    def geom(values):
        # 中文：计算比值的几何平均；空列表返回 None。
        # English: Compute the geometric mean of ratios; return None for an empty list.
        if not values:
            return None
        return math.exp(sum(math.log(v) for v in values) / len(values))

    geom_c = geom(c_ratios)
    geom_rust = geom(rust_ratios)

    out_path = os.path.abspath(args.out)
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    with open(out_path, "w", encoding="utf-8", newline="") as f:
        writer = csv.writer(f, delimiter="\t", lineterminator="\n")
        writer.writerow(
            [
                "kernel",
                "li_p50_s",
                "li_p95_s",
                "c_p50_s",
                "rust_p50_s",
                "c_native_p50_s",
                "ratio_c_over_li",
                "ratio_rust_over_li",
                "ratio_c_native_over_c",
                "samples",
                "outliers_li",
                "outliers_c",
                "outliers_rust",
                "li_runner",
                "c_runner",
                "rust_runner",
                "li_raw",
                "c_raw",
                "rust_raw",
            ]
        )
        for row in comparisons:
            writer.writerow(
                [
                    row["kernel"],
                    "%.9f" % row["li_p50_s"],
                    "%.9f" % row["li_p95_s"],
                    "%.9f" % row["c_p50_s"],
                    "%.9f" % row["rust_p50_s"]
                    if row["rust_p50_s"] is not None
                    else "",
                    "%.9f" % row["c_native_p50_s"]
                    if row["c_native_p50_s"] is not None
                    else "",
                    "%.6f" % row["ratio_c_over_li"],
                    "%.6f" % row["ratio_rust_over_li"]
                    if row["ratio_rust_over_li"] is not None
                    else "",
                    "%.6f" % row["ratio_c_native_over_c"]
                    if row["ratio_c_native_over_c"] is not None
                    else "",
                    row["samples"],
                    row["outliers_li"],
                    row["outliers_c"],
                    row["outliers_rust"],
                    row["li_runner"],
                    row["c_runner"],
                    row["rust_runner"],
                    row["li_raw"],
                    row["c_raw"],
                    row["rust_raw"],
                ]
            )

    summary_lines = [
        "comparison (ratio = reference P50 / li P50; >1.00 means li faster; measurement record, not by itself a gate verdict)"
    ]
    if runner_mismatch:
        summary_lines.append(
            "WARNING: implementations used different execution runners (for example qemu user-mode vs direct); ratios are not performance-comparable and are smoke-only"
        )
    for row in comparisons:
        parts = [
            "kernel=%s",
            "li_p50_s=%.9f",
            "li_p95_s=%.9f",
            "c_p50_s=%.9f",
        ]
        values = [
            row["kernel"],
            row["li_p50_s"],
            row["li_p95_s"],
            row["c_p50_s"],
        ]
        if row["rust_p50_s"] is not None:
            parts.append("rust_p50_s=%.9f")
            values.append(row["rust_p50_s"])
        if row["c_native_p50_s"] is not None:
            parts.append("c_native_p50_s=%.9f")
            values.append(row["c_native_p50_s"])
        parts.extend(
            [
                "ratio_c_over_li=%.6f",
                "samples=%s",
                "outliers_li=%s",
                "outliers_c=%s",
                "outliers_rust=%s",
            ]
        )
        values.extend(
            [
                row["ratio_c_over_li"],
                row["samples"],
                row["outliers_li"] or "unknown",
                row["outliers_c"] or "unknown",
                row["outliers_rust"] or "unknown",
            ]
        )
        if row["ratio_rust_over_li"] is not None:
            parts.append("ratio_rust_over_li=%.6f")
            values.append(row["ratio_rust_over_li"])
        if row["ratio_c_native_over_c"] is not None:
            parts.append("ratio_c_native_over_c=%.6f")
            values.append(row["ratio_c_native_over_c"])
        summary_lines.append((" ".join(parts)) % tuple(values))
    if geom_c is not None:
        summary_lines.append("geometric_mean_ratio_c_over_li=%.6f" % geom_c)
    if geom_rust is not None:
        summary_lines.append("geometric_mean_ratio_rust_over_li=%.6f" % geom_rust)
        summary_lines.append("kernels_with_rust=%d" % len(rust_ratios))
    if missing_rust:
        summary_lines.append("kernels_missing_rust=%s" % ",".join(missing_rust))
    summary_text = "\n".join(summary_lines) + "\n"
    sys.stdout.write(summary_text)
    if args.summary_out:
        summary_path = os.path.abspath(args.summary_out)
        os.makedirs(os.path.dirname(summary_path), exist_ok=True)
        with open(summary_path, "w", encoding="utf-8") as f:
            f.write(summary_text)
    return 0


def main():
    # 中文：解析子命令与参数并返回进程退出码。
    # English: Parse subcommands and arguments and return the process exit status.
    parser = argparse.ArgumentParser(
        description="Benchmark timer and reporter / 基准计时与报告工具"
    )
    sub = parser.add_subparsers(dest="mode", required=True)

    time_parser = sub.add_parser("time", help="measure one command / 测量单个命令")
    time_parser.add_argument("--samples", type=int, default=30)
    time_parser.add_argument("--warmups", type=int, default=5)
    time_parser.add_argument("--expected", type=int, required=True)
    time_parser.add_argument("--raw", required=True)
    time_parser.add_argument("--label", required=True)
    time_parser.add_argument("--wrap", default="")
    time_parser.add_argument("command", nargs="+")
    time_parser.set_defaults(func=cmd_time)

    report_parser = sub.add_parser("report", help="compare results / 对比结果")
    report_parser.add_argument("--results", required=True)
    report_parser.add_argument("--out", required=True)
    report_parser.add_argument("--summary-out", default="")
    report_parser.set_defaults(func=cmd_report)

    args = parser.parse_args()
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
