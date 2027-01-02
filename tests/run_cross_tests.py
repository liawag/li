#!/usr/bin/env python3
"""跨目标（M6 Tier 1/2）编译与最小运行验证脚本。

Cross-target (M6 Tier 1/2) compile and minimal-run verification script.

- 编译每个目标并核对产物格式魔数；
- Tier 2 linux 目标经 qemu-user 直接运行并核对退出码；
- 裸机目标经 qemu-user gdbstub 连接到终止陷阱读取返回值寄存器；
- FreeBSD 目标经 qemu-x86_64-strace 核对 FreeBSD exit(1) 系统调用参数
  （Linux 宿主 qemu 将 syscall 1 解释为 write(fd=status, ...)）；
- Windows/Darwin 目标无运行环境，仅做编译与格式核对并标记 skipped。
"""
import glob
import os
import random
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LI = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "build", "li")
CASES = os.path.join(ROOT, "tests", "cases")

RUN_CASES = {
    "return42.li": 42,
    "params.li": 42,
    "recursion.li": 120,
    "control.li": 215,
    "chinese.li": 33,
    "loop.li": 77,
    "equiv_en.li": 16,
    "equiv_zh.li": 16,
    "m4_arith.li": 42,
    "m5_regalloc.li": 187,
    "m5_inline.li": 42,
    "m5_const_divmod.li": 42,
    "cfg_cross.li": {
        "x86_64-unknown-linux-gnu": 73,
        "aarch64-unknown-linux-gnu": 73,
        "x86_64-pc-windows-msvc": 74,
        "aarch64-apple-darwin": 73,
        "riscv64gc-unknown-linux-gnu": 73,
        "riscv64gc-unknown-none-elf": 44,
        "armv7-unknown-linux-gnueabihf": 81,
        "thumbv7em-none-eabihf": 52,
        "x86_64-unknown-freebsd": 73,
    },
}

TARGETS = {
    "native": "x86_64-unknown-linux-gnu",
    "aarch64": "aarch64-unknown-linux-gnu",
    "windows": "x86_64-pc-windows-msvc",
    "darwin": "aarch64-apple-darwin",
    "riscv-linux": "riscv64gc-unknown-linux-gnu",
    "riscv-bare": "riscv64gc-unknown-none-elf",
    "armv7": "armv7-unknown-linux-gnueabihf",
    "thumb-bare": "thumbv7em-none-eabihf",
    "freebsd": "x86_64-unknown-freebsd",
}


def find_tool(names):
    for n in names:
        p = shutil.which(n)
        if p:
            return p
    return None


QEMU = {
    "native": None,
    "aarch64": find_tool(["qemu-aarch64-static", "qemu-aarch64"]),
    "riscv-linux": find_tool(["qemu-riscv64-static", "qemu-riscv64"]),
    "riscv-bare": find_tool(["qemu-riscv64-static", "qemu-riscv64"]),
    "armv7": find_tool(["qemu-arm-static", "qemu-arm"]),
    "thumb-bare": find_tool(["qemu-arm-static", "qemu-arm"]),
    "freebsd": find_tool(["qemu-x86_64-static", "qemu-x86_64"]),
}


def build(target, src, out):
    for suffix in ("", ".liinc"):
        try:
            os.remove(out + suffix)
        except FileNotFoundError:
            pass
    r = subprocess.run(
        [LI, "build", "--no-cache", "--target", target, "-o", out, src],
        capture_output=True, text=True,
    )
    return r.returncode == 0, r.stderr


def run_gdb(qemu, prog, arch):
    """在终止陷阱处经 gdbstub 读取返回值寄存器（ARM: r0；RISC-V: a0=x10）。

    gdbstub 端口偶发竞争/启动偏慢时重试（新端口 + 新进程），避免测试抖动。
    """
    last = None
    for _ in range(3):
        value, err = _run_gdb_once(qemu, prog, arch)
        if err == "":
            return value, err
        last = (value, err)
        if "attach failed" not in err:
            return last
    return last


def _run_gdb_once(qemu, prog, arch):
    port = random.randint(20000, 45000)
    proc = subprocess.Popen(
        [qemu, "-g", str(port), prog],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
    )
    sock = None
    try:
        for _ in range(250):
            if proc.poll() is not None:
                break
            try:
                sock = socket.create_connection(("127.0.0.1", port), timeout=2)
                break
            except OSError:
                time.sleep(0.02)
        if sock is None:
            return None, "gdbstub attach failed"
        sock.settimeout(5)
        buf = b""

        def send(data):
            ck = sum(data.encode()) & 0xFF
            sock.sendall(("$%s#%02x" % (data, ck)).encode())

        def recv():
            nonlocal buf
            while True:
                if b"$" in buf and b"#" in buf:
                    i = buf.index(b"$")
                    j = buf.index(b"#", i)
                    if len(buf) >= j + 3:
                        data = buf[i + 1:j].decode()
                        buf = buf[j + 3:]
                        sock.sendall(b"+")
                        return data
                chunk = sock.recv(4096)
                if not chunk:
                    raise EOFError("gdbstub closed")
                buf += chunk

        send("?")
        recv()
        send("c")
        stop = recv()
        send("g")
        regs = recv()
        if not stop.startswith(("T05", "S05")):
            return None, "unexpected stop %s" % stop
        raw = bytes.fromhex(regs)
        if arch == "arm":
            return int.from_bytes(raw[0:4], "little"), ""
        # RISC-V: 64-bit registers x0..x31 then pc；a0 = x10。
        return int.from_bytes(raw[10 * 8:11 * 8], "little"), ""
    except Exception as exc:  # noqa: BLE001 - 测试脚本需要报告任意通信错误
        return None, "gdbstub error: %s" % exc
    finally:
        if sock is not None:
            try:
                sock.close()
            except OSError:
                pass
        proc.kill()
        proc.wait()


def run_freebsd(qemu, prog):
    """FreeBSD syscall 1 (exit) 参数验证（Linux qemu 按 write(fd, ...) 记录）。"""
    try:
        r = subprocess.run(
            [qemu, "-strace", prog],
            capture_output=True, text=True, timeout=5,
        )
    except subprocess.TimeoutExpired:
        return None
    m = re.search(r"write\((\d+),", r.stderr)
    if not m:
        return None
    return int(m.group(1))


def main():
    failures = 0
    passed = 0
    skipped = 0
    tmp = tempfile.mkdtemp(prefix="li-cross-")
    for fname, expected_map in RUN_CASES.items():
        src = os.path.join(CASES, fname)
        is_map = isinstance(expected_map, dict)
        for key, triple in TARGETS.items():
            # 中文：chinese.li 的入口函数名为非 ASCII（主）；PE/Mach-O 目标的入口符号按清单固定为
            #      main/_main，故仅在 ELF 目标上验证中文入口。格式验证仍由 return42/cfg_cross 覆盖。
            # English: chinese.li names its entry function with non-ASCII (主); PE/Mach-O
            #      target entry symbols are fixed to main/_main by the manifest, so Chinese
            #      entry is verified on ELF targets only. Format checks still cover return42/cfg_cross.
            if key in ("windows", "darwin") and fname == "chinese.li":
                continue
            out = os.path.join(tmp, "%s-%s" % (fname.replace(".li", ""), key))
            ok, err = build(triple, src, out)
            if not ok:
                print("FAIL build %s %s: %s" % (fname, triple, err.strip()[:200]))
                failures += 1
                continue
            expected = expected_map[triple] if is_map else expected_map
            if key in ("windows", "darwin"):
                data = open(out, "rb").read(4)
                magic_ok = (
                    data[:2] == b"MZ" if key == "windows"
                    else data[:4] in (b"\xcf\xfa\xed\xfe", b"\xfe\xed\xfa\xcf")
                )
                if not magic_ok:
                    print("FAIL format %s %s" % (fname, triple))
                    failures += 1
                else:
                    skipped += 1
                continue
            if key == "native":
                # 中文：本机默认目标为 Linux ELF；非 Linux 宿主（如 macOS）无法直接执行 ELF，仅保留编译与格式校验。
                # English: The default native target is Linux ELF; non-Linux hosts (such as macOS)
                #          cannot execute ELF directly, so keep compile and format checks only.
                if sys.platform != "linux":
                    skipped += 1
                    continue
                got = subprocess.run([out]).returncode
            elif key == "freebsd":
                if QEMU[key] is None:
                    skipped += 1
                    continue
                got = run_freebsd(QEMU[key], out)
            elif key in ("riscv-bare", "thumb-bare"):
                if QEMU[key] is None:
                    skipped += 1
                    continue
                arch = "arm" if key == "thumb-bare" else "riscv"
                got, derr = run_gdb(QEMU[key], out, arch)
                if got is None:
                    print("FAIL run %s %s: %s" % (fname, triple, derr))
                    failures += 1
                    continue
            else:
                if QEMU[key] is None:
                    skipped += 1
                    continue
                try:
                    got = subprocess.run(
                        [QEMU[key], out], capture_output=True, timeout=5
                    ).returncode
                except subprocess.TimeoutExpired:
                    got = None
            if got is not None and (got & 0xFF) == (expected & 0xFF):
                passed += 1
            else:
                print("FAIL run %s %s: got %s expected %s" %
                      (fname, triple, got, expected))
                failures += 1
    shutil.rmtree(tmp, ignore_errors=True)
    print("cross_targets: %d passed, %d failed, %d format-only skipped" %
          (passed, failures, skipped))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
