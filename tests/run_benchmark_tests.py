#!/usr/bin/env python3
# 中文：基准脚本回归测试：校验清单、计时/报告逻辑、冷编译与增量基准 JSON 输出；若存在 Rust 与 C 编译器则额外运行一次小型运行基准。仅使用 Python 标准库。
# English: Benchmark script regression tests: validate the manifest, timer/report logic, cold-compile and incremental JSON output; when Rust and a C compiler are available, also run a small runtime benchmark. Uses only the Python standard library.
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BENCH = ROOT / "benchmarks"
LI_BIN = os.environ.get("LI_BIN", str(ROOT / "build" / "li"))
TAB = "\t"


def fail(message):
    # 中文：打印失败原因并以非零退出码终止。
    # English: Print the failure reason and exit with a non-zero status.
    print("FAIL:", message, file=sys.stderr)
    sys.exit(1)


def check_manifest():
    # 中文：校验 manifest.tsv 的基本结构、唯一内核名、期望退出码范围与源文件存在性。
    # English: Check basic manifest.tsv structure, unique kernel names, expected exit range, and source-file existence.
    rows = []
    for line in (BENCH / "manifest.tsv").read_text(encoding="utf-8").splitlines():
        if not line or line.startswith("#"):
            continue
        cols = line.split(TAB)
        if cols[0] == "kernel":
            if len(cols) != 6:
                fail("manifest header must have 6 columns: %r" % line)
            continue
        if len(cols) != 6:
            fail("manifest row must have 6 columns: %r" % line)
        name, expected, _input, li_src, c_src, rust_src = cols
        if not expected.isdigit() or not (0 <= int(expected) <= 255):
            fail("bad expected exit for %s: %s" % (name, expected))
        for rel in (li_src, c_src, rust_src):
            if not (BENCH / rel).is_file():
                fail("missing source %s for %s" % (rel, name))
        rows.append(name)
    if len(set(rows)) != len(rows) or not rows:
        fail("manifest kernel names must be non-empty and unique")
    print("ok manifest (%d kernels)" % len(rows))


def check_timer(tmp):
    # 中文：运行 bench_timer time 子命令，校验 7 个统计字段均为数值且保留数合法。
    # English: Run bench_timer time and verify its seven statistics fields are numeric and kept count is valid.
    raw = tmp / "raw.tsv"
    cmd = [
        sys.executable,
        str(BENCH / "bench_timer.py"),
        "time",
        "--samples", "3",
        "--warmups", "1",
        "--expected", "7",
        "--raw", str(raw),
        "--label", "selftest",
        "--",
        sys.executable, "-c", "import sys; sys.exit(7)",
    ]
    proc = subprocess.run(cmd, capture_output=True, text=True)
    if proc.returncode != 0:
        fail("bench_timer time failed: %s" % proc.stderr)
    fields = proc.stdout.split()
    if len(fields) != 7:
        fail("bench_timer time must print 7 fields: %r" % proc.stdout)
    try:
        values = [float(v) for v in fields[:5]]
        kept, outliers = int(fields[5]), int(fields[6])
    except ValueError:
        fail("bench_timer time fields are not numeric: %r" % fields)
    if not (0 <= kept <= 3) or kept + outliers != 3:
        fail("kept/outliers mismatch: %d/%d" % (kept, outliers))
    if not (values[0] <= values[1] <= values[2] <= values[3]):
        fail("min/P50/P95/P99 are not ordered: %r" % values)
    if not raw.is_file() or not raw.read_text(encoding="utf-8").startswith("sample\tseconds\tkept"):
        fail("raw sample file missing or malformed")
    print("ok bench_timer time")


def check_report(tmp):
    # 中文：用合成 results.tsv 运行 bench_timer report，校验比值、几何平均与输出列。
    # English: Run bench_timer report on synthetic results.tsv and verify ratios, geometric mean, and output columns.
    results = tmp / "synthetic-results.tsv"
    header = ["kernel", "impl", "expected", "samples", "kept_samples", "outliers", "min_s", "p50_s", "p95_s", "p99_s", "mean_s", "runner", "raw_data"]
    lines = [TAB.join(header)]

    def row(kernel, impl, p50, expected="3"):
        # 中文：生成一条最小结果行；其他时间字段等于 p50。
        # English: Build one minimal result row with other timing fields equal to p50.
        return TAB.join([kernel, impl, expected, "30", "30", "0", p50, p50, p50, p50, p50, "direct", "raw.tsv"])

    for kernel, li_p50, c_p50, rust_p50 in (
        ("k1", "0.001", "0.002", "0.004"),
        ("k2", "0.002", "0.001", "0.002"),
    ):
        lines.append(row(kernel, "li", li_p50))
        lines.append(row(kernel, "c", c_p50))
        lines.append(row(kernel, "rust", rust_p50))
    results.write_text("\n".join(lines) + "\n", encoding="utf-8")
    out = tmp / "comparison.tsv"
    summary = tmp / "summary.txt"
    proc = subprocess.run(
        [sys.executable, str(BENCH / "bench_timer.py"), "report", "--results", str(results), "--out", str(out), "--summary-out", str(summary)],
        capture_output=True, text=True,
    )
    if proc.returncode != 0:
        fail("bench_timer report failed: %s" % proc.stderr)
    text = summary.read_text(encoding="utf-8")
    expected_geom_c = (2.0 * 0.5) ** 0.5
    expected_geom_r = (4.0 * 1.0) ** 0.5
    if "geometric_mean_ratio_c_over_li=%.6f" % expected_geom_c not in text:
        fail("unexpected C geometric mean in summary: %s" % text)
    if "geometric_mean_ratio_rust_over_li=%.6f" % expected_geom_r not in text:
        fail("unexpected Rust geometric mean in summary: %s" % text)
    if "ratio_c_over_li=2.000000" not in text or "ratio_rust_over_li=4.000000" not in text:
        fail("per-kernel ratios missing from summary: %s" % text)
    if not out.is_file() or "ratio_rust_over_li" not in out.read_text(encoding="utf-8").splitlines()[0]:
        fail("comparison.tsv missing expected columns")
    print("ok bench_timer report")


def check_compile_benchmarks(tmp):
    # 中文：运行小规模冷编译与增量基准，校验 JSON 结构与样本统计；要求 LI_BIN 可执行。
    # English: Run small cold-compile and incremental benchmarks and verify JSON structure and statistics; requires an executable LI_BIN.
    if not (os.path.isfile(LI_BIN) and os.access(LI_BIN, os.X_OK)):
        fail("LI_BIN is not executable: %s" % LI_BIN)
    cold_json = tmp / "cold.json"
    proc = subprocess.run(
        [sys.executable, str(BENCH / "cold_compile_bench.py"), "--samples", "1", "--lines", "6000", "--li-bin", LI_BIN, "--json-out", str(cold_json)],
        capture_output=True, text=True,
    )
    if proc.returncode != 0:
        fail("cold_compile_bench failed: %s" % proc.stderr[-1000:])
    data = json.loads(cold_json.read_text(encoding="utf-8"))
    for cmd in ("check", "build"):
        res = data.get("results", {}).get(cmd)
        if not res or res["stats"]["count"] != 1 or res["samples"][0]["exit_code"] != 0:
            fail("cold-compile JSON missing valid %s results" % cmd)
        if res["peak_rss_kb"] <= 0:
            fail("cold-compile peak RSS not recorded")
    print("ok cold_compile_bench")

    inc_json = tmp / "inc.json"
    proc = subprocess.run(
        [sys.executable, str(BENCH / "incremental_compile_bench.py"), "--samples", "3", "--lines", "4000", "--li-bin", LI_BIN, "--json-out", str(inc_json)],
        capture_output=True, text=True,
    )
    if proc.returncode != 0:
        fail("incremental_compile_bench failed: %s" % proc.stderr[-1000:])
    inc = json.loads(inc_json.read_text(encoding="utf-8"))
    if len(inc.get("samples", [])) != 3 or inc["stats_ms"]["p95"] <= 0:
        fail("incremental JSON missing three samples or positive P95")
    if not all(row["reused"] > 0 for row in inc["samples"]):
        fail("incremental samples did not report cache reuse")
    print("ok incremental_compile_bench")


def check_runtime_benchmark(tmp):
    # 中文：若 rustc 与 C 编译器可用，运行 SAMPLES=2 的小型运行基准并校验行数与几何平均输出；否则跳过。
    # English: If rustc and a C compiler are available, run a small runtime benchmark with SAMPLES=2 and verify row count and geometric mean output; otherwise skip.
    if shutil.which("rustc") is None or (shutil.which(os.environ.get("CC", "cc")) is None):
        print("skip runtime benchmark (rustc or C compiler unavailable)")
        return
    env = dict(os.environ)
    env.update({
        "LI_BIN": LI_BIN,
        "SAMPLES": "2",
        "WARMUPS": "1",
        "BENCH_BUILD_DIR": str(tmp / "bench-build"),
        "BENCH_RESULTS_DIR": str(tmp / "bench-results"),
    })
    proc = subprocess.run(["sh", str(BENCH / "run_benchmarks.sh")], capture_output=True, text=True, env=env)
    if proc.returncode != 0:
        fail("run_benchmarks.sh failed: %s" % proc.stderr[-2000:])
    results = (tmp / "bench-results" / "results.tsv").read_text(encoding="utf-8").splitlines()
    rows = [line for line in results[1:] if line]
    if len(rows) != 16:
        fail("runtime results must have 16 rows (4 kernels x 4 implementations), got %d" % len(rows))
    summary = (tmp / "bench-results" / "summary.txt").read_text(encoding="utf-8")
    for key in ("geometric_mean_ratio_c_over_li=", "geometric_mean_ratio_rust_over_li="):
        if key not in summary:
            fail("runtime summary missing %s" % key)
    print("ok runtime benchmark")


def main():
    # 中文：依次运行全部基准回归检查，任一失败即退出非零。
    # English: Run all benchmark regression checks in order; exit non-zero on any failure.
    tmp = Path(tempfile.mkdtemp(prefix="li-bench-test-"))
    try:
        check_manifest()
        check_timer(tmp)
        check_report(tmp)
        check_compile_benchmarks(tmp)
        check_runtime_benchmark(tmp)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print("benchmark suite: all checks passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
