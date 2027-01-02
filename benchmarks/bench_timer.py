#!/usr/bin/env python3
# 中文：M5 基准计时与报告辅助脚本；仅使用 Python 标准库，支持 time 与 report 两个子命令。
# English: M5 benchmark timing and reporting helper; uses only the Python standard library and provides time and report subcommands.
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
    # 中文：先执行预热，再采样并保留全部原始数据（含是否保留标记），按 Tukey IQR 规则剔除离群样本后输出 min/median/mean、保留数与剔除数；每次执行都核对期望退出码。
    # English: Run warmups, collect samples while retaining all raw data with keep flags, then remove outliers per Tukey IQR and print min/median/mean plus kept and outlier counts; every run verifies the expected exit code.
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
    kept_samples = [raw_samples[index] for index in kept]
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

    minimum = min(kept_samples)
    median = statistics.median(kept_samples)
    mean = sum(kept_samples) / len(kept_samples)
    print(
        "%.9f %.9f %.9f %d %d"
        % (minimum, median, mean, len(kept_samples), outlier_count)
    )
    return 0


def cmd_report(args):
    # 中文：读取 results.tsv，校验期望退出码与重复行，按内核配对 li 与 C 的中位数，计算比值（C/li，>1 表示 li 更快）、几何平均，并在执行器不同时提示不可做性能比较。
    # English: Read results.tsv, validate expected exit codes and duplicate rows, pair li and C medians per kernel, compute ratios (C/li, >1 means li is faster) and the geometric mean, and warn when runners differ so ratios are not performance-comparable.
    order = []
    by_kernel = {}
    try:
        with open(args.results, "r", encoding="utf-8", newline="") as f:
            reader = csv.DictReader(f, delimiter="\t")
            required = ["kernel", "impl", "expected", "samples", "median_s", "raw_data"]
            if reader.fieldnames is None or any(name not in reader.fieldnames for name in required):
                print("error: malformed results header", file=sys.stderr)
                return 2
            for row in reader:
                kernel = row["kernel"]
                impl = row["impl"]
                if not kernel or not impl:
                    print("error: empty kernel or impl name", file=sys.stderr)
                    return 2
                if impl not in ("li", "c"):
                    print(
                        "error: unexpected impl %r for kernel %s" % (impl, kernel),
                        file=sys.stderr,
                    )
                    return 2
                try:
                    expected_value = int(row["expected"])
                    sample_count = int(row["samples"])
                except (TypeError, ValueError):
                    print(
                        "error: invalid expected/samples for kernel %s" % kernel,
                        file=sys.stderr,
                    )
                    return 2
                if expected_value < 0 or expected_value > 255:
                    print(
                        "error: expected exit status out of range for kernel %s: %d"
                        % (kernel, expected_value),
                        file=sys.stderr,
                    )
                    return 2
                if sample_count < 1:
                    print(
                        "error: invalid samples for kernel %s: %s"
                        % (kernel, row["samples"]),
                        file=sys.stderr,
                    )
                    return 2
                if kernel not in by_kernel:
                    order.append(kernel)
                    by_kernel[kernel] = {}
                if impl in by_kernel[kernel]:
                    print(
                        "error: duplicate %s row for kernel %s" % (impl, kernel),
                        file=sys.stderr,
                    )
                    return 2
                by_kernel[kernel][impl] = row
    except OSError as exc:
        print("error: cannot read results: %s" % exc, file=sys.stderr)
        return 2

    comparisons = []
    ratios = []
    any_runner_mismatch = False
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
        if int(li_row["expected"]) != int(c_row["expected"]):
            print(
                "error: expected exit status mismatch for kernel %s" % kernel,
                file=sys.stderr,
            )
            return 2
        try:
            li_median = float(li_row["median_s"])
            c_median = float(c_row["median_s"])
        except ValueError:
            print("error: invalid median for kernel %s" % kernel, file=sys.stderr)
            return 2
        if (
            not math.isfinite(li_median)
            or not math.isfinite(c_median)
            or li_median <= 0.0
            or c_median <= 0.0
        ):
            print("error: non-positive median for kernel %s" % kernel, file=sys.stderr)
            return 2
        li_runner = li_row.get("runner", "unknown")
        c_runner = c_row.get("runner", "unknown")
        if li_runner != c_runner:
            any_runner_mismatch = True
        ratio = c_median / li_median
        ratios.append(ratio)
        comparisons.append(
            {
                "kernel": kernel,
                "li_median_s": li_median,
                "c_median_s": c_median,
                "ratio_c_over_li": ratio,
                "samples": li_row["samples"],
                "li_outliers": li_row.get("outliers", ""),
                "c_outliers": c_row.get("outliers", ""),
                "li_runner": li_runner,
                "c_runner": c_runner,
                "li_raw": li_row["raw_data"],
                "c_raw": c_row["raw_data"],
            }
        )

    if not comparisons:
        print("error: no comparison rows", file=sys.stderr)
        return 1

    out_path = os.path.abspath(args.out)
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    with open(out_path, "w", encoding="utf-8", newline="") as f:
        writer = csv.writer(f, delimiter="\t", lineterminator="\n")
        writer.writerow(
            [
                "kernel",
                "li_median_s",
                "c_median_s",
                "ratio_c_over_li",
                "samples",
                "li_outliers",
                "c_outliers",
                "li_runner",
                "c_runner",
                "li_raw",
                "c_raw",
            ]
        )
        for row in comparisons:
            writer.writerow(
                [
                    row["kernel"],
                    "%.9f" % row["li_median_s"],
                    "%.9f" % row["c_median_s"],
                    "%.6f" % row["ratio_c_over_li"],
                    row["samples"],
                    row["li_outliers"],
                    row["c_outliers"],
                    row["li_runner"],
                    row["c_runner"],
                    row["li_raw"],
                    row["c_raw"],
                ]
            )

    geometric_mean = math.exp(sum(math.log(r) for r in ratios) / len(ratios))
    summary_lines = [
        "comparison (ratio = C median / li median; >1.00 means li faster; local non-formal measurement only)",
    ]
    if any_runner_mismatch:
        summary_lines.append(
            "WARNING: li and C used different execution runners (for example qemu user-mode vs direct); ratios are not performance-comparable and are smoke-only"
        )
    for row in comparisons:
        summary_lines.append(
            "kernel=%s li_median_s=%.9f c_median_s=%.9f ratio_c_over_li=%.6f samples=%s outliers_li=%s outliers_c=%s runners=%s/%s"
            % (
                row["kernel"],
                row["li_median_s"],
                row["c_median_s"],
                row["ratio_c_over_li"],
                row["samples"],
                row["li_outliers"] or "unknown",
                row["c_outliers"] or "unknown",
                row["li_runner"],
                row["c_runner"],
            )
        )
    summary_lines.append("geometric_mean_ratio_c_over_li=%.6f" % geometric_mean)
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
        description="M5 benchmark timer and reporter / M5 基准计时与报告工具"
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
