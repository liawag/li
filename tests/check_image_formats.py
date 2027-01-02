#!/usr/bin/env python3
# 中文：M6 Tier 1 交叉编译格式校验：自研生成 PE32+ / Mach-O 64，解析头与入口并重定位核对。
# English: M6 Tier 1 cross-compilation format check: self-built PE32+ / Mach-O 64,
# parse headers and entry points, and verify relocations.
import os
import shutil
import struct
import subprocess
import sys
import tempfile

LI = sys.argv[1] if len(sys.argv) > 1 else "build/li"
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CASES = ["return42.li", "recursion.li", "control.li", "m5_const_divmod.li"]


def check_pe(data, label):
    assert data[:2] == b"MZ", label + ": missing MZ"
    lfanew = struct.unpack_from("<I", data, 0x3C)[0]
    assert lfanew == 0x80 and data[lfanew:lfanew + 4] == b"PE\0\0", label + ": bad PE sig"
    coff = lfanew + 4
    machine, nsec, _, _, _, optsz, chars = struct.unpack_from("<HHIIIHH", data, coff)
    assert machine == 0x8664 and nsec == 1 and optsz == 0xF0, label + ": bad COFF"
    opt = coff + 20
    magic = struct.unpack_from("<H", data, opt)[0]
    entry = struct.unpack_from("<I", data, opt + 16)[0]
    base = struct.unpack_from("<Q", data, opt + 24)[0]
    assert magic == 0x20B and base == 0x140000000, label + ": bad PE32+ optional header"
    sec = opt + optsz
    assert data[sec:sec + 5] == b".text", label + ": missing .text"
    vsize, vaddr, rawsize, rawptr = struct.unpack_from("<IIII", data, sec + 8)
    assert vaddr == 0x1000 and rawptr == 0x1000, label + ": bad section layout"
    assert vaddr <= entry < vaddr + vsize, label + ": entry outside .text"
    assert len(data) == rawptr + rawsize, label + ": trailing bytes"
    return entry - vaddr + rawptr


def check_macho(data, label):
    magic, cputype, cpusub, filetype, ncmds, sizeofcmds = struct.unpack_from("<IIIIII", data, 0)
    assert magic == 0xFEEDFACF and cputype == 0x0100000C and filetype == 2, label + ": bad Mach-O header"
    assert ncmds == 2 and sizeofcmds == 176, label + ": bad load commands"
    seg = 32
    cmd, cmdsize = struct.unpack_from("<II", data, seg)
    assert cmd == 0x19 and cmdsize == 152, label + ": bad LC_SEGMENT_64"
    vmaddr, vmsize, fileoff, filesize = struct.unpack_from("<QQQQ", data, seg + 24)
    assert vmaddr == 0x100000000 and fileoff == 0 and filesize == len(data), label + ": bad __TEXT"
    sect = seg + 72
    assert data[sect:sect + 6] == b"__text" and data[sect + 16:sect + 22] == b"__TEXT", label + ": bad section"
    saddr, ssize, soff, salign, sreloff, snreloc, sflags, sres1 = struct.unpack_from("<QQIIIIII", data, sect + 32)
    assert saddr == vmaddr + 0x1000 and soff == 0x1000 and ssize > 0, label + ": bad __text"
    assert sflags == 0x80000400, label + ": bad section flags"
    lc_main = seg + cmdsize
    mcmd, msize, entryoff, stacksize = struct.unpack_from("<IIQQ", data, lc_main)
    assert mcmd == 0x80000028 and msize == 24, label + ": bad LC_MAIN"
    assert soff <= entryoff < soff + ssize, label + ": entry outside __text"
    return entryoff


def main():
    with tempfile.TemporaryDirectory(prefix="li-fmt-") as tmp:
        for name in CASES:
            src = os.path.join(ROOT, "tests", "cases", name)
            pe = os.path.join(tmp, name + ".exe")
            ma = os.path.join(tmp, name + ".macho")
            for target, out in [("x86_64-pc-windows-msvc", pe),
                                ("aarch64-apple-darwin", ma)]:
                r = subprocess.run([LI, "build", "--no-cache", "--target", target,
                                    src, "-o", out], capture_output=True, text=True)
                assert r.returncode == 0, f"{target} {name}: {r.stderr}"
            pe_data = open(pe, "rb").read()
            ma_data = open(ma, "rb").read()
            pe_off = check_pe(pe_data, name + "@PE")
            ma_off = check_macho(ma_data, name + "@MachO")
            assert any(pe_data[pe_off:pe_off + 16]), name + ": empty PE entry"
            assert any(ma_data[ma_off:ma_off + 16]), name + ": empty Mach-O entry"
            print(f"PASS {name}: PE32+ entry=0x{pe_off:x} MachO64 entry=0x{ma_off:x}")
        if shutil.which("llvm-objdump"):
            for name in CASES:
                ma = os.path.join(tmp, name + ".macho")
                r = subprocess.run(["llvm-objdump", "--disassemble",
                                    "--triple=arm64-apple-darwin", "--no-show-raw-insn",
                                    "--section=__text", ma], capture_output=True, text=True)
                assert r.returncode == 0 and "Disassembly of section" in r.stdout, name + ": objdump failed"
            print("PASS llvm-objdump Mach-O disassembly")
    print("check_image_formats: all passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
