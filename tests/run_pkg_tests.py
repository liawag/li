#!/usr/bin/env python3
"""M8/M9/M10 package ecosystem tests: manifest, lock, pkg, publish, install, keygen, site, audit, official libs."""
import concurrent.futures
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LI = os.environ.get("LI_BIN", str(ROOT / "build" / "li"))
TMP = Path(tempfile.mkdtemp(prefix="li_pkg_suite_"))
passed = 0
failed = 0


def ok(name):
    global passed
    passed += 1
    print(f"PASS {name}")


def fail(name, detail):
    global failed
    failed += 1
    print(f"FAIL {name}: {detail}")


def run(args, **kw):
    return subprocess.run(args, capture_output=True, text=True, **kw)


def make_demo(d: Path, name="demo", version="0.1.0"):
    (d / "src").mkdir(parents=True, exist_ok=True)
    (d / "tests").mkdir(exist_ok=True)
    (d / "docs").mkdir(exist_ok=True)
    (d / "li.toml").write_text(
        "manifest-version = 1\n"
        'edition = "2026"\n\n'
        "[package]\n"
        f'name = "{name}"\nversion = "{version}"\nlicense = "Apache-2.0 OR MIT"\n'
        'description = "Demo package"\ndescription-zh = "示例包"\n\n'
        "[lib]\n"
        f'name = "{name}"\npath = "src/lib.li"\n\n'
        "[permissions]\n"
        'read = ["src/**"]\nnetwork = false\nexec = false\n'
    )
    (d / "src" / "lib.li").write_text(
        "/// @zh-CN 两数相加。\n/// @en Adds two integers.\n"
        '@bilingual("相加")\npub fn add(x: i32, y: i32) -> i32 {\n    return x + y;\n}\n'
    )
    (d / "tests" / "test_add.li").write_text(
        "@entry(main)\npub fn main() -> i32 {\n"
        "    if add(20, 22) == 42 {\n        return 0;\n    }\n    return 1;\n}\n"
    )
    (d / "docs" / "zh-CN.md").write_text("# 示例\n")
    (d / "docs" / "en.md").write_text("# Demo\n")


def test_manifest_negative():
    base = TMP / "mf"
    make_demo(base)
    r = run([LI, "manifest", "check", str(base)])
    if r.returncode == 0:
        ok("manifest_positive")
    else:
        fail("manifest_positive", r.stderr)

    def mutate(name, old, new, expect):
        d = TMP / f"mf_{name}"
        if d.exists():
            shutil.rmtree(d)
        shutil.copytree(base, d)
        t = (d / "li.toml").read_text()
        assert old in t, (name, old)
        (d / "li.toml").write_text(t.replace(old, new, 1))
        rr = run([LI, "manifest", "check", str(d)])
        if rr.returncode == 1 and expect in rr.stderr:
            ok(f"manifest_{name}")
        else:
            fail(f"manifest_{name}", f"rc={rr.returncode} err={rr.stderr.strip()}")

    mutate("unknown_key", "network = false", "bogus = true", "LI-MANIFEST-0002")
    mutate("bad_value", 'edition = "2026"', 'edition = "2025"', "LI-MANIFEST-0003")
    mutate("missing_target", 'path = "src/lib.li"', 'path = "src/missing.li"', "LI-MANIFEST-0004")
    mutate("path_escape", 'path = "src/lib.li"', 'path = "../lib.li"', "LI-MANIFEST-0004")
    mutate("reserved_feature", 'edition = "2026"', 'edition = "2026"\n\n[features]\nstd = []', "LI-CFG-0003")
    mutate("undeclared_feature", 'edition = "2026"', 'edition = "2026"\n\n[features]\nx = ["missing"]', "LI-CFG-0002")
    mutate("float_value", "network = false", "network = 1.5", "LI-MANIFEST-0003")
    # CRLF
    d = TMP / "mf_crlf"
    if d.exists():
        shutil.rmtree(d)
    shutil.copytree(base, d)
    data = (d / "li.toml").read_bytes().replace(b"\n", b"\r\n")
    (d / "li.toml").write_bytes(data)
    rr = run([LI, "manifest", "check", str(d)])
    if rr.returncode == 1 and "LI-MANIFEST-0001" in rr.stderr:
        ok("manifest_crlf_rejected")
    else:
        fail("manifest_crlf_rejected", rr.stderr)
    # dependency path escape
    d = TMP / "mf_dep"
    if d.exists():
        shutil.rmtree(d)
    shutil.copytree(base, d)
    t = (d / "li.toml").read_text() + '\n[dependencies]\nbad = { path = "../outside" }\n'
    (d / "li.toml").write_text(t)
    rr = run([LI, "manifest", "check", str(d)])
    if rr.returncode == 1 and "LI-MANIFEST-0004" in rr.stderr:
        ok("manifest_dep_escape")
    else:
        fail("manifest_dep_escape", rr.stderr)


def test_lock_and_pkg():
    d = TMP / "pkg"
    make_demo(d)
    key = TMP / "key"
    r = run([LI, "keygen", "--out", str(key)])
    if r.returncode != 0 or not (TMP / "key.key").exists() or not (TMP / "key.pub").exists():
        fail("keygen", r.stderr)
        return
    ok("keygen")
    kfile = str(TMP / "key.key")
    r1 = run([LI, "lock", "--key", kfile, str(d)])
    if r1.returncode != 0 or not (d / "li.lock").exists():
        fail("lock_write", r1.stderr)
        return
    ok("lock_write")
    lock1 = (d / "li.lock").read_bytes()
    mtime1 = (d / "li.lock").stat().st_mtime_ns
    r2 = run([LI, "update", str(d)])
    lock2 = (d / "li.lock").read_bytes()
    if r2.returncode == 0 and lock1 == lock2:
        ok("lock_deterministic_unchanged")
    else:
        fail("lock_deterministic_unchanged", r2.stderr)
    r3 = run([LI, "lock", str(d)])
    if r3.returncode == 0 and "up to date" in r3.stdout:
        ok("lock_verify")
    else:
        fail("lock_verify", r3.stderr + r3.stdout)
    # tamper signature
    bad = lock1.replace(b"lock-signature = \"", b"lock-signature = \"0")
    (d / "li.lock").write_bytes(bad)
    r4 = run([LI, "lock", str(d)])
    if r4.returncode == 1 and "LI-LOCK-0003" in r4.stderr:
        ok("lock_signature_tamper")
    else:
        fail("lock_signature_tamper", r4.stderr)
    # restore, then manifest inconsistency
    (d / "li.lock").write_bytes(lock1)
    orig = (d / "li.toml").read_text()
    (d / "li.toml").write_text(orig.replace('version = "0.1.0"', 'version = "0.1.1"', 1))
    r5 = run([LI, "lock", str(d)])
    if r5.returncode == 1 and "LI-LOCK-0002" in r5.stderr:
        ok("lock_manifest_mismatch")
    else:
        fail("lock_manifest_mismatch", r5.stderr)
    (d / "li.toml").write_text(orig)
    # package test / build
    rt = run([LI, "pkg", "test", str(d)])
    if rt.returncode == 0 and "1 passed" in rt.stdout:
        ok("pkg_test")
    else:
        fail("pkg_test", rt.stdout + rt.stderr)
    rb = run([LI, "pkg", "build", str(d)])
    prov = d / "target" / "provenance.json"
    if rb.returncode == 0 and prov.exists() and '"permissions":["read"]' in prov.read_text():
        ok("pkg_build_provenance")
    else:
        fail("pkg_build_provenance", rb.stderr + (prov.read_text() if prov.exists() else ""))
    # pack and verify
    arch = TMP / "demo.liar"
    rp = run([LI, "pkg", "pack", str(d), "--key", kfile, "-o", str(arch)])
    if rp.returncode != 0:
        fail("pkg_pack", rp.stderr)
        return
    ok("pkg_pack")
    rv = run([LI, "pkg", "verify", str(arch), "--pubkey", str(TMP / "key.pub")])
    if rv.returncode == 0:
        ok("pkg_verify")
    else:
        fail("pkg_verify", rv.stderr)
    data = bytearray(arch.read_bytes())
    data[-1] ^= 0xFF
    (TMP / "tampered.liar").write_bytes(data)
    rv2 = run([LI, "pkg", "verify", str(TMP / "tampered.liar")])
    if rv2.returncode == 1 and "LI-LOCK-0003" in rv2.stderr:
        ok("pkg_verify_tamper")
    else:
        fail("pkg_verify_tamper", rv2.stderr)
    # unsigned archive
    arch2 = TMP / "unsigned.liar"
    run([LI, "pkg", "pack", str(d), "-o", str(arch2)])
    rv3 = run([LI, "pkg", "verify", str(arch2)])
    rv4 = run([LI, "pkg", "verify", str(arch2), "--allow-unsigned"])
    if rv3.returncode == 1 and "LI-LOCK-0003" in rv3.stderr and rv4.returncode == 0:
        ok("pkg_verify_unsigned")
    else:
        fail("pkg_verify_unsigned", rv3.stderr + rv4.stderr)


def test_malicious_hook():
    d = TMP / "hoo"
    make_demo(d)
    key = str(TMP / "key.key")
    (d / "build.li").write_text(
        'extern "C" {\n    @link_name("li_c_test_posix")\n    fn li_c_test_posix() -> i32;\n}\n'
        "@entry(main)\npub fn main() -> i32 {\n    let mut r: i32 = 0;\n"
        "    unsafe {\n        r = li_c_test_posix();\n    }\n    return r;\n}\n"
    )
    t = (d / "li.toml").read_text() + '\n[build]\nscript = "build.li"\n'
    (d / "li.toml").write_text(t)
    rl = run([LI, "lock", "--key", key, "--update", str(d)])
    if rl.returncode != 0:
        fail("malicious_hook_lock", rl.stderr)
        return
    rb = run([LI, "pkg", "build", str(d)])
    if rb.returncode == 1 and "LI-PERM-0001" in rb.stderr:
        ok("malicious_hook_denied")
    else:
        fail("malicious_hook_denied", f"rc={rb.returncode} err={rb.stderr}")
    audit = d / "target" / "build-audit.jsonl"
    if audit.exists() and '"denied":true' in audit.read_text():
        ok("malicious_hook_audit")
    else:
        fail("malicious_hook_audit", audit.read_text() if audit.exists() else "missing")
    # 允许 read/write 后同一脚本可通过（沙箱能力显式授予）
    t = (d / "li.toml").read_text().replace("network = false\nexec = false", "network = false\nexec = false\n\n[permissions.build]\nread = true\nwrite = true")
    (d / "li.toml").write_text(t)
    run([LI, "lock", "--key", key, "--update", str(d)])
    rb2 = run([LI, "pkg", "build", str(d)])
    if rb2.returncode == 0:
        ok("hook_granted_permission")
    else:
        fail("hook_granted_permission", rb2.stderr)


def test_publish_install():
    src = TMP / "pubsrc"
    make_demo(src)
    idx = TMP / "index"
    store = TMP / "store"
    key = str(TMP / "key.key")
    run([LI, "lock", "--key", key, str(src)])
    r = run([LI, "publish", str(src), "--index", str(idx), "--key", key])
    if r.returncode == 0:
        ok("publish")
    else:
        fail("publish", r.stderr)
        return
    ri = run([LI, "install", "demo@0.1.0", "--index", str(idx), "--store", str(store), "--offline"])
    installed = store / "packages" / "demo" / "0.1.0"
    if ri.returncode == 0 and (installed / "li.toml").exists() and (installed / "src" / "lib.li").exists():
        ok("install_offline")
    else:
        fail("install_offline", ri.stderr)
    # object store is content addressed
    objs = list((store / "objects").glob("*"))
    if len(objs) == 1 and len(objs[0].name) == 64:
        ok("content_addressed_store")
    else:
        fail("content_addressed_store", str(objs))
    # tamper archive
    bad_store = TMP / "store_bad"
    idx_bad = TMP / "index_bad"
    shutil.copytree(idx, idx_bad)
    archfiles = list((idx_bad / "store").glob("*.liar"))
    data = bytearray(archfiles[0].read_bytes())
    data[-1] ^= 1
    archfiles[0].write_bytes(data)
    ri2 = run([LI, "install", "demo@0.1.0", "--index", str(idx_bad), "--store", str(bad_store), "--offline"])
    if ri2.returncode == 1 and "LI-LOCK-0003" in ri2.stderr:
        ok("install_tamper_rejected")
    else:
        fail("install_tamper_rejected", ri2.stderr)
    # tamper metadata signature
    idx_meta = TMP / "index_meta"
    shutil.copytree(idx, idx_meta)
    meta = idx_meta / "packages" / "demo" / "0.1.0.toml"
    mt = meta.read_text()
    meta.write_text(mt.replace('version = "0.1.0"', 'version = "0.1.9"', 1))
    ri3 = run([LI, "install", "demo@0.1.0", "--index", str(idx_meta), "--store", str(TMP / "store3"), "--offline"])
    if ri3.returncode == 1 and "LI-LOCK-0003" in ri3.stderr:
        ok("install_metadata_tamper_rejected")
    else:
        fail("install_metadata_tamper_rejected", ri3.stderr)
    # network index denied
    ri4 = run([LI, "install", "demo", "--index", "https://example.invalid/index", "--store", str(TMP / "store4"), "--offline"])
    if ri4.returncode == 1 and "LI-PERM-0001" in ri4.stderr:
        ok("install_offline_network_rejected")
    else:
        fail("install_offline_network_rejected", ri4.stderr)


def test_site_audit():
    r = run([LI, "site", "--check", "--root", str(ROOT)])
    if r.returncode == 0 and "0 errors" in r.stdout:
        ok("site_check")
    else:
        fail("site_check", r.stdout + r.stderr)
    out = TMP / "site"
    r2 = run([LI, "site", "--out", str(out), "--root", str(ROOT)])
    if r2.returncode == 0 and (out / "zh-CN" / "index.html").exists() and (out / "en" / "index.html").exists() and not list(out.rglob("*.tmp")):
        ok("site_generate")
    else:
        fail("site_generate", r2.stderr + r2.stdout)
    r3 = run([LI, "audit", "--root", str(ROOT)])
    try:
        data = json.loads(r3.stdout)
    except Exception as exc:
        fail("audit_json", f"{exc}: {r3.stdout[:120]!r}")
        return
    if r3.returncode == 0 and data["summary"]["total"] >= 20 and data["summary"]["failed"] == 0 and all(p["lock_signed"] for p in data["packages"]):
        ok("audit_repo")
    else:
        fail("audit_repo", str(data.get("summary")))
    l3 = [l.strip() for l in (ROOT / "libs" / "L3_PACKAGES.txt").read_text().splitlines() if l.strip()]
    good = 0
    for rel in l3:
        p = ROOT / rel
        if (p / "bench.json").exists() and (p / "cross-targets.json").exists():
            cross = json.loads((p / "cross-targets.json").read_text())
            if any(t["status"] == "passed" for t in cross["targets"]) and all(t["status"] in ("passed", "unverified") for t in cross["targets"]):
                good += 1
    if len(l3) == 20 and good == 20:
        ok("l3_evidence")
    else:
        fail("l3_evidence", f"l3={len(l3)} good={good}")


def test_libs():
    pkgs = sorted(ROOT.glob("libs/*/*/*/li.toml"))
    dirs = [str(p.parent) for p in pkgs]

    def check(d):
        r = run([LI, "manifest", "check", d])
        if r.returncode != 0:
            return (d, "manifest", r.stderr)
        r = run([LI, "pkg", "test", d])
        if r.returncode != 0:
            return (d, "test", r.stderr + r.stdout)
        return None

    fails = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=8) as ex:
        for res in ex.map(check, dirs):
            if res:
                fails.append(res)
    if len(dirs) >= 20 and not fails:
        ok(f"official_libs_{len(dirs)}")
    else:
        fail("official_libs", f"count={len(dirs)} fails={fails[:3]}")


def main():
    tests = [test_manifest_negative, test_lock_and_pkg, test_malicious_hook,
             test_publish_install, test_site_audit, test_libs]
    for t in tests:
        try:
            t()
        except Exception as exc:
            fail(t.__name__, f"exception: {exc!r}")
    print(f"pkg suite: {passed} passed, {failed} failed")
    shutil.rmtree(TMP, ignore_errors=True)
    return 0 if failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
