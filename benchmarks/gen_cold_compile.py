#!/usr/bin/env python3
"""Deterministic million-line li source generator for the cold-compile benchmark.

Usage: python3 benchmarks/gen_cold_compile.py [line_count] [output_path]

The output is a single translation unit of small `i32` functions (one entry
`main` plus private helpers), semantically valid under the currently implemented
language subset, and depends only on the requested line count so runs are reproducible.
"""

import sys


def generate(line_count):
    lines = [
        "@entry(main)",
        "pub fn main() -> i32 {",
        "    return f0(1);",
        "}",
    ]
    i = 0
    while len(lines) < line_count:
        lines.append(f"priv fn f{i}(x: i32) -> i32 {{")
        lines.append(f"    let a0: i32 = x + {i};")
        lines.append(f"    let a1: i32 = x + {i + 1};")
        lines.append(f"    let a2: i32 = x + {i + 2};")
        lines.append("    let b: i32 = a0 + a1 + a2;")
        lines.append("    if b > 100 { return b - 100; }")
        lines.append("    return b + 1;")
        lines.append("}")
        i += 1
    return "\n".join(lines) + "\n"


def main():
    line_count = int(sys.argv[1]) if len(sys.argv) > 1 else 1_000_000
    out_path = sys.argv[2] if len(sys.argv) > 2 else "large.li"
    text = generate(line_count)
    with open(out_path, "w", encoding="utf-8") as handle:
        handle.write(text)
    print(f"generated {out_path}: {len(text.splitlines())} lines, "
          f"{len(text.encode('utf-8'))} bytes")


if __name__ == "__main__":
    main()
