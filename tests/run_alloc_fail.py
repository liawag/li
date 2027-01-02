#!/usr/bin/env python3
"""Allocation-failure injection sweep for check and build paths.

Injects a NULL return at consecutive allocation points through an LD_PRELOAD
library and verifies the compiler exits cleanly (no signal, no crash).
"""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

LI = sys.argv[1]
PRELOAD = sys.argv[2]
TMP = Path(tempfile.mkdtemp(prefix="li_alloc_fail_"))
SRC = TMP / "sample.li"
SRC.write_text(
    "/// @zh-CN 加法。\n/// @en Adds.\n@bilingual(\"加法\")\n"
    "pub fn add(a: i32, b: i32) -> i32 {\n    return a + b;\n}\n\n"
    "@entry(main)\npub fn main() -> i32 {\n    let x: i32 = add(20, 22);\n"
    "    if x == 42 {\n        return 0;\n    }\n    return 1;\n}\n",
    encoding="utf-8",
)

ldd = subprocess.run(["ldd", LI], capture_output=True, text=True)
if "libasan" in ldd.stdout or "libubsan" in ldd.stdout:
    print("alloc_fail: skipped under sanitizer runtime (LD_PRELOAD limited)")
    sys.exit(0)

crashes = []
checked = 0
for n in range(1, 160):
    env = dict(os.environ)
    env["LD_PRELOAD"] = PRELOAD
    env["LI_ALLOC_FAIL_AT"] = str(n)
    r = subprocess.run([LI, "check", str(SRC)], capture_output=True,
                       text=True, env=env, timeout=20)
    checked += 1
    if r.returncode < 0 or r.returncode not in (0, 1, 2, 101, 134):
        crashes.append(("check", n, r.returncode, r.stderr[-200:]))

for n in range(1, 260):
    env = dict(os.environ)
    env["LD_PRELOAD"] = PRELOAD
    env["LI_ALLOC_FAIL_AT"] = str(n)
    out = TMP / f"out_{n}"
    r = subprocess.run([LI, "build", "--no-cache", str(SRC), "-o", str(out)],
                       capture_output=True, text=True, env=env, timeout=20)
    checked += 1
    if r.returncode < 0 or r.returncode not in (0, 1, 2, 101, 134):
        crashes.append(("build", n, r.returncode, r.stderr[-200:]))

print(f"alloc_fail: {checked} injection points checked, {len(crashes)} crashes")
if crashes:
    for item in crashes[:20]:
        print(f"  {item[0]} fail_at={item[1]} rc={item[2]} stderr={item[3]!r}")
    sys.exit(1)
