#!/usr/bin/env python3
# 中文：从 Python 的 Unicode 数据库生成 XID_Start / XID_Continue 区间表。
# English: Generate XID_Start / XID_Continue range tables from Python's Unicode database.
import sys

def ranges(values):
    out = []
    for value in values:
        if out and value == out[-1][1] + 1:
            out[-1][1] = value
        else:
            out.append([value, value])
    return out

start = []
cont = []
for cp in range(0x80, 0x110000):
    ch = chr(cp)
    if ch.isidentifier():
        start.append(cp)
    if ("a" + ch).isidentifier():
        cont.append(cp)

out = sys.stdout
out.write("/* 中文：自动生成文件，请勿手工编辑；由 scripts/gen_xid.py 生成。 */\n")
out.write("/* English: Generated file, do not edit by hand; produced by scripts/gen_xid.py. */\n")
for name, items in (("XID_START_RANGES", ranges(start)),
                    ("XID_CONTINUE_RANGES", ranges(cont))):
    out.write("static const uint32_t %s[][2] = {\n" % name)
    for lo, hi in items:
        out.write("    {0x%04X, 0x%04X},\n" % (lo, hi))
    out.write("};\n")
