#!/usr/bin/env python3
"""Run benchmark and cross-target evidence checks for the 20 L3 packages."""
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LI = sys.argv[1] if len(sys.argv) > 1 else str(ROOT / "build" / "li")

TARGETS = [
    ("x86_64-unknown-linux-gnu", "tier1", "native", None),
    ("aarch64-unknown-linux-gnu", "tier1", "qemu-user",
     shutil.which("qemu-aarch64-static") or shutil.which("qemu-aarch64")),
    ("riscv64gc-unknown-linux-gnu", "tier2", "qemu-user",
     shutil.which("qemu-riscv64-static") or shutil.which("qemu-riscv64")),
]


def combined_source(pkg: Path) -> bytes:
    lib = (pkg / "src" / "lib.li").read_bytes()
    test = (pkg / "tests" / "test_unit.li").read_bytes()
    return lib + b"\n" + test


def main() -> int:
    pkgs = [line.strip() for line in (ROOT / "libs" / "L3_PACKAGES.txt").read_text().splitlines() if line.strip()]
    failures = []
    for rel in pkgs:
        pkg = ROOT / rel
        # benchmark
        r = subprocess.run([LI, "pkg", "bench", str(pkg)], capture_output=True, text=True)
        m = re.search(r"BENCH bench_core: (\d+) ms", r.stdout)
        if r.returncode != 0 or not m:
            failures.append((rel, "bench", r.stderr + r.stdout))
            ms = None
        else:
            ms = int(m.group(1))
        bench = {
            "tool": "li pkg bench",
            "benchmark": "benches/bench_core.li",
            "iterations": 20000,
            "time_ms": ms,
            "status": "passed" if ms is not None else "failed",
        }
        (pkg / "bench.json").write_text(json.dumps(bench, indent=2) + "\n")

        # cross-target verification
        src = combined_source(pkg)
        records = []
        with tempfile.TemporaryDirectory(prefix="li_l3_") as td:
            tdp = Path(td)
            srcfile = tdp / "combined.li"
            srcfile.write_bytes(src)
            for triple, tier, mode, qemu in TARGETS:
                out = tdp / triple.replace("-", "_")
                br = subprocess.run(
                    [LI, "build", "--no-cache", "--target", triple, str(srcfile), "-o", str(out)],
                    capture_output=True, text=True)
                rec = {
                    "target": triple,
                    "tier": tier,
                    "verification": mode,
                    "build": "passed" if br.returncode == 0 else "failed",
                    "format": "not-verified",
                    "run": "not-verified",
                    "exit_code": None,
                    "status": "failed",
                }
                if br.returncode == 0 and out.exists():
                    data = out.read_bytes()[:20]
                    magic = data[:4]
                    if triple.startswith("x86_64") and magic == b"\x7fELF":
                        rec["format"] = "ELF64"
                    elif magic == b"\x7fELF":
                        rec["format"] = "ELF64"
                    else:
                        rec["format"] = "unknown"
                    if triple == "x86_64-unknown-linux-gnu":
                        rr = subprocess.run([str(out)], capture_output=True)
                        rec["exit_code"] = rr.returncode
                        rec["run"] = "passed" if rr.returncode == 0 else "failed"
                        rec["status"] = "passed" if rr.returncode == 0 else "failed"
                    elif qemu:
                        rr = subprocess.run([qemu, str(out)], capture_output=True)
                        rec["exit_code"] = rr.returncode
                        rec["run"] = "passed" if rr.returncode == 0 else "failed"
                        rec["status"] = "passed" if rr.returncode == 0 else "failed"
                    else:
                        rec["run"] = "unverified"
                        rec["status"] = "unverified"
                records.append(rec)
                if rec["status"] == "failed":
                    failures.append((rel, triple, br.stderr[:200]))
        evidence = {
            "package": rel,
            "source_sha256": hashlib.sha256(src).hexdigest(),
            "targets": records,
        }
        (pkg / "cross-targets.json").write_text(json.dumps(evidence, indent=2) + "\n")
        print(f"L3 {rel}: bench={ms}ms targets={[x['status'] for x in records]}")
    if failures:
        print("FAILURES:", failures[:5])
        return 1
    print(f"L3 evidence complete for {len(pkgs)} packages")
    return 0


if __name__ == "__main__":
    sys.exit(main())
