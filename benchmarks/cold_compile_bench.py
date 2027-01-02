#!/usr/bin/env python3
"""M5 cold-compile gate runner: 1M-line build/check time and peak RSS.

Usage:
  LI_BIN=/path/to/li python3 benchmarks/cold_compile_bench.py [samples]

Each sample runs a fresh compiler process (cold, no incremental cache) on a
deterministically generated 1M-line source file, records wall time and peak
child RSS (ru_maxrss, KiB on Linux), and prints median/min/max plus every
sample. No network access and no writes outside the temporary directory.
"""

import os
import resource
import shutil
import statistics
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_cold_compile  # noqa: E402

LINE_COUNT = 1_000_000


def run_once(li_bin, cmd, src, out_path):
    before = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss
    start = time.monotonic()
    proc = subprocess.run(
        [li_bin, cmd, src] + (["-o", out_path] if cmd == "build" else []),
        stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
    elapsed = time.monotonic() - start
    after = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss
    if proc.returncode != 0:
        sys.stderr.write(proc.stderr)
        raise SystemExit(f"{cmd} failed with exit code {proc.returncode}")
    peak_kb = max(after, before)
    return elapsed, peak_kb


def main():
    samples = int(sys.argv[1]) if len(sys.argv) > 1 else 5
    li_bin = os.environ.get("LI_BIN", os.path.join(HERE, "..", "li"))
    if not os.path.isfile(li_bin):
        raise SystemExit(f"LI_BIN not found: {li_bin}")

    work = tempfile.mkdtemp(prefix="li-cold-")
    try:
        src = os.path.join(work, "large.li")
        with open(src, "w", encoding="utf-8") as handle:
            handle.write(gen_cold_compile.generate(LINE_COUNT))
        print(f"source: {LINE_COUNT} lines, {os.path.getsize(src)} bytes")
        for cmd in ("check", "build"):
            times = []
            peaks = []
            for index in range(samples):
                out_path = os.path.join(work, f"large-{index}.bin")
                elapsed, peak_kb = run_once(li_bin, cmd, src, out_path)
                times.append(elapsed)
                peaks.append(peak_kb)
                print(f"  {cmd} sample {index + 1}: {elapsed:.3f}s "
                      f"peak={peak_kb}KB")
                if os.path.exists(out_path):
                    os.remove(out_path)
            print(
                f"{cmd}: median={statistics.median(times):.3f}s "
                f"min={min(times):.3f}s max={max(times):.3f}s "
                f"peak_rss={max(peaks)}KB")
        print("gate: cold compile <=10s and peak RSS <=0.5GB (512000KB)")
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    main()
