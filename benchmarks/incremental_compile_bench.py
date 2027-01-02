#!/usr/bin/env python3
"""Incremental-compile benchmark for the M5 gate (spec §5.2).

Protocol: prime the cache with one cold build, then perform N modifications
(each touching one function body constant) and rebuild to the SAME output
path with a fresh compiler process per sample. Reports per-sample wall time,
cache-hit status parsed from `--progress`, and the 95th percentile against
the <100 ms gate.

Usage: python3 benchmarks/incremental_compile_bench.py [samples] [line_count] [li_bin]

Defaults: 20 samples, 60,000 lines, <repo>/build/li. The source generator is
deterministic; each modification edits a different `f{i}` body so every
sample has exactly one invalidated function (its inlined callers are
invalidated too, which the cache reports faithfully).
"""

import re
import statistics
import subprocess
import sys
import tempfile
import time
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
GEN = REPO / "benchmarks" / "gen_cold_compile.py"


def run(cmd, **kw):
    return subprocess.run(cmd, capture_output=True, text=True, **kw)


def main():
    samples = int(sys.argv[1]) if len(sys.argv) > 1 else 20
    line_count = int(sys.argv[2]) if len(sys.argv) > 2 else 60000
    li_bin = sys.argv[3] if len(sys.argv) > 3 else str(REPO / "build" / "li")

    tmp = Path(tempfile.mkdtemp(prefix="li-incr-bench-"))
    src = tmp / "large.li"
    out = tmp / "large.bin"
    cache = Path(str(out) + ".liinc")

    r = run(["python3", str(GEN), str(line_count), str(src)])
    if r.returncode != 0:
        print("generator failed:", r.stderr)
        return 2
    orig = src.read_text(encoding="utf-8")

    # 中文：预热缓存：首次冷建 + 一次整图命中重建。
    # English: prime the cache: one cold build plus one whole-image-hit rebuild.
    t0 = time.perf_counter()
    r = run([li_bin, "build", str(src), "-o", str(out)])
    cold_s = time.perf_counter() - t0
    if r.returncode != 0:
        print("cold build failed:", r.stderr[-2000:])
        return 2
    r = run([li_bin, "build", "--progress", str(src), "-o", str(out)])
    if r.returncode != 0 or "cache: image hit" not in r.stderr:
        print("image-hit rebuild failed:", r.stderr[-2000:])
        return 2

    fn_count = None
    results = []
    for i in range(samples):
        # 中文：每次修改一个不同的函数体常量（x + i -> x + i + 1000）。
        # English: change one distinct function-body constant per sample (x + i -> x + i + 1000).
        target = f"let a0: i32 = x + {i};"
        repl = f"let a0: i32 = x + {i} + 1000;"
        if target not in orig:
            print("modification target missing:", target)
            return 2
        src.write_text(orig.replace(target, repl, 1), encoding="utf-8")

        t0 = time.perf_counter()
        r = run([li_bin, "build", "--progress", str(src), "-o", str(out)])
        elapsed_ms = (time.perf_counter() - t0) * 1000.0
        if r.returncode != 0:
            print("incremental build failed:", r.stderr[-2000:])
            return 2
        m = re.search(r"cache: (\d+)/(\d+) functions reused", r.stderr)
        if m is None:
            print("no cache status line in:", r.stderr[-500:])
            return 2
        reused, total = int(m.group(1)), int(m.group(2))
        fn_count = total
        results.append((elapsed_ms, reused, total))

    times = sorted(t for t, _, _ in results)
    p50 = statistics.median(times)
    p95 = times[max(0, int(round(0.95 * len(times))) - 1)]
    min_reuse = min(reused for _, reused, _ in results)
    max_reuse = max(reused for _, reused, _ in results)
    ok = p95 < 100.0

    print(f"project: {line_count} lines, {fn_count} functions, cold build {cold_s:.3f} s")
    print(f"samples: {len(results)} modifications, same output path, fresh process each")
    for t, reused, total in results:
        print(f"  {t:8.2f} ms  cache: {reused}/{total} reused")
    print(f"p50 = {p50:.2f} ms, p95 = {p95:.2f} ms (gate <100 ms), "
          f"reused range {min_reuse}-{max_reuse}/{fn_count}")
    print("GATE:", "PASS" if ok else "FAIL")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
