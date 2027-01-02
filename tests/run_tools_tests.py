#!/usr/bin/env python3
"""M8 toolchain integration tests: fmt, lint, doc, lsp, dap, sandbox, bilingual-check."""
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LI = os.environ.get("LI_BIN", str(ROOT / "build" / "li"))
TMP = Path(tempfile.mkdtemp(prefix="li_tools_"))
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


def test_fmt():
    src = TMP / "bad.li"
    src.write_text("@entry(main)\npub fn main()->i32{\nlet x:i32=1+2;\nif x==3{return x;}else{return 0;}\n}\n")
    r = run([LI, "fmt", "--check", str(src)])
    if r.returncode == 1:
        ok("fmt_check")
    else:
        fail("fmt_check", f"rc={r.returncode}")
    r1 = run([LI, "fmt", str(src)])
    r2 = run([LI, "fmt", "-"], input=r1.stdout)
    # stdin may not be supported; use a file
    fmt1 = TMP / "fmt1.li"
    fmt1.write_text(r1.stdout)
    r2 = run([LI, "fmt", str(fmt1)])
    if r1.returncode == 0 and r2.returncode == 0 and r1.stdout == r2.stdout and "    let x: i32 = 1 + 2;" in r1.stdout:
        ok("fmt_idempotent")
    else:
        fail("fmt_idempotent", f"rc={r1.returncode}/{r2.returncode} out={r1.stdout!r}")
    r3 = run([LI, "fmt", "--write", str(src)])
    r4 = run([LI, "fmt", "--check", str(src)])
    if r3.returncode == 0 and r4.returncode == 0:
        ok("fmt_write")
    else:
        fail("fmt_write", f"rc={r3.returncode} check={r4.returncode}")


def test_lint():
    bad = TMP / "lint_bad.li"
    bad.write_text(
        "@entry(main)\npub fn main() -> i32 {\n"
        "    let unused: i32 = 5;\n"
        "    let \u0430: i32 = 1;\n"
        "    let a: i32 = 2;\n"
        "    return a;\n"
        "    let dead: i32 = 3;\n"
        "}\n"
    )
    r = run([LI, "lint", str(bad)])
    codes = {c: c in r.stderr for c in ("LI-LINT-0001", "LI-LINT-0004", "LI-LINT-0005")}
    if r.returncode == 0 and all(codes.values()):
        ok("lint_warnings")
    else:
        fail("lint_warnings", f"rc={r.returncode} rc_err={r.stderr!r} codes={codes}")
    r2 = run([LI, "lint", "--deny", str(bad)])
    if r2.returncode == 1:
        ok("lint_deny")
    else:
        fail("lint_deny", f"rc={r2.returncode}")
    clean = TMP / "clean.li"
    clean.write_text("@entry(main)\npub fn main() -> i32 {\n    let a: i32 = 2;\n    return a;\n}\n")
    r3 = run([LI, "lint", str(clean)])
    if r3.returncode == 0 and "LI-LINT" not in r3.stderr:
        ok("lint_clean")
    else:
        fail("lint_clean", r3.stderr)


def test_doc():
    f = TMP / "doc.li"
    f.write_text(
        "/// @zh-CN 加法示例。\n/// @en Add example.\n"
        "@bilingual(\"\u76f8\u52a0\")\npub fn add(x: i32, y: i32) -> i32 {\n    return x + y;\n}\n"
    )
    r = run([LI, "doc", str(f)])
    rj = run([LI, "doc", "--format", "json", str(f)])
    try:
        data = json.loads(rj.stdout)
    except Exception as exc:
        fail("doc_json", f"{exc}: {rj.stdout[:120]!r}")
        return
    if r.returncode == 0 and "add" in r.stdout and "x: i32" in r.stdout and data["functions"][0]["name"] == "add":
        ok("doc_md_json")
    else:
        fail("doc_md_json", f"md={r.stdout[:120]!r} json={rj.stdout[:120]!r}")


def lsp_send(p, obj):
    body = json.dumps(obj, ensure_ascii=False).encode()
    p.stdin.write(b"Content-Length: %d\r\n\r\n" % len(body) + body)
    p.stdin.flush()


def lsp_recv(p):
    headers = {}
    while True:
        line = p.stdout.readline()
        if not line:
            return None
        if line in (b"\r\n", b"\n"):
            break
        k, _, v = line.decode().partition(":")
        headers[k.strip().lower()] = v.strip()
    n = int(headers.get("content-length", "0"))
    return json.loads(p.stdout.read(n).decode())


def test_lsp():
    p = subprocess.Popen([LI, "lsp"], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    uri = "file:///tmp/li_lsp_test.li"
    bad = "@entry(main)\npub fn main() -> i32 {\n    return missing;\n}\n"
    good = "@entry(main)\npub fn main() -> i32 {\n    return 42;\n}\n"
    seq = 1

    def req(method, params):
        nonlocal seq
        seq += 1
        lsp_send(p, {"jsonrpc": "2.0", "id": seq, "method": method, "params": params})

    req("initialize", {"processId": None, "rootUri": None, "capabilities": {}})
    init = lsp_recv(p)
    lsp_send(p, {"jsonrpc": "2.0", "method": "initialized", "params": {}})
    lsp_send(p, {"jsonrpc": "2.0", "method": "textDocument/didOpen",
                 "params": {"textDocument": {"uri": uri, "languageId": "li", "version": 1, "text": bad}}})
    diag1 = None
    for _ in range(4):
        msg = lsp_recv(p)
        if msg and msg.get("method") == "textDocument/publishDiagnostics":
            diag1 = msg
            break
    lsp_send(p, {"jsonrpc": "2.0", "method": "textDocument/didChange",
                 "params": {"textDocument": {"uri": uri, "version": 2},
                            "contentChanges": [{"text": good}]}})
    diag2 = None
    for _ in range(4):
        msg = lsp_recv(p)
        if msg and msg.get("method") == "textDocument/publishDiagnostics":
            diag2 = msg
            break
    if init and init.get("result", {}).get("capabilities", {}).get("hoverProvider"):
        ok("lsp_initialize")
    else:
        fail("lsp_initialize", str(init))
    if diag1 and any(d.get("code", "").startswith("LI-") for d in diag1["params"]["diagnostics"]):
        ok("lsp_diagnostics")
    else:
        fail("lsp_diagnostics", str(diag1))
    if diag2 is not None and len(diag2["params"]["diagnostics"]) == 0:
        ok("lsp_diagnostics_cleared")
    else:
        fail("lsp_diagnostics_cleared", str(diag2))
    req("textDocument/hover", {"textDocument": {"uri": uri}, "position": {"line": 1, "character": 10}})
    hover = lsp_recv(p)
    if hover and hover.get("result") and "main" in hover["result"]["contents"]["value"]:
        ok("lsp_hover")
    else:
        fail("lsp_hover", str(hover))
    req("textDocument/formatting", {"textDocument": {"uri": uri}, "options": {"tabSize": 4, "insertSpaces": True}})
    fmt = lsp_recv(p)
    if fmt and isinstance(fmt.get("result"), list):
        ok("lsp_formatting")
    else:
        fail("lsp_formatting", str(fmt))
    req("shutdown", None)
    shut = lsp_recv(p)
    lsp_send(p, {"jsonrpc": "2.0", "method": "exit", "params": None})
    try:
        rc = p.wait(timeout=5)
    except subprocess.TimeoutExpired:
        p.kill()
        rc = -1
    if shut and shut.get("result", "x") is None and rc == 0:
        ok("lsp_shutdown_exit")
    else:
        fail("lsp_shutdown_exit", f"{shut} rc={rc}")


def dap_send(p, obj):
    body = json.dumps(obj).encode()
    p.stdin.write(b"Content-Length: %d\r\n\r\n" % len(body) + body)
    p.stdin.flush()


def dap_recv(p):
    headers = {}
    while True:
        line = p.stdout.readline()
        if not line:
            return None
        if line in (b"\r\n", b"\n"):
            break
        k, _, v = line.decode().partition(":")
        headers[k.strip().lower()] = v.strip()
    return json.loads(p.stdout.read(int(headers.get("content-length", "0"))).decode())


def test_dap():
    src = TMP / "dbg.li"
    src.write_text(
        "priv fn add(a: i32, b: i32) -> i32 {\n"
        "    let s = a + b;\n    return s;\n}\n\n"
        "@entry(main)\npub fn main() -> i32 {\n"
        "    let x = 10;\n    let y = 20;\n    let z = add(x, y);\n"
        "    let w = z * 2;\n    return w;\n}\n"
    )
    p = subprocess.Popen([LI, "dap"], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    seq = 1

    def req(cmd, args=None):
        nonlocal seq
        m = {"seq": seq, "type": "request", "command": cmd, "arguments": args or {}}
        seq += 1
        dap_send(p, m)
        return m["seq"]

    req("initialize", {"adapterID": "li"})
    r = dap_recv(p)
    ev = dap_recv(p)
    req("launch", {"program": str(src)})
    r = dap_recv(p)
    req("setBreakpoints", {"source": {"path": str(src)}, "breakpoints": [{"line": 2}]})
    r = dap_recv(p)
    req("configurationDone")
    stopped = None
    for _ in range(5):
        m = dap_recv(p)
        if m and m.get("event") == "stopped":
            stopped = m
            break
    if stopped and stopped["body"]["line"] == 2:
        ok("dap_breakpoint")
    else:
        fail("dap_breakpoint", str(stopped))
    req("stackTrace", {"threadId": 1})
    st = dap_recv(p)
    req("scopes", {"frameId": st["body"]["stackFrames"][0]["id"]})
    sc = dap_recv(p)
    req("variables", {"variablesReference": sc["body"]["scopes"][0]["variablesReference"]})
    vs = dap_recv(p)
    vals = {v["name"]: v["value"] for v in vs["body"]["variables"]}
    req("next", {"threadId": 1})
    dap_recv(p)
    nxt = None
    for _ in range(4):
        m = dap_recv(p)
        if m and m.get("event") == "stopped":
            nxt = m
            break
    if vals.get("a") == "10" and vals.get("b") == "20" and nxt and nxt["body"]["line"] == 3:
        ok("dap_stack_variables_step")
    else:
        fail("dap_stack_variables_step", f"{vals} {nxt}")
    req("continue", {"threadId": 1})
    dap_recv(p)
    code = None
    for _ in range(8):
        m = dap_recv(p)
        if m is None:
            break
        if m.get("event") == "exited":
            code = m["body"]["exitCode"]
        if m.get("event") == "terminated":
            break
    req("disconnect")
    dap_recv(p)
    try:
        rc = p.wait(timeout=5)
    except subprocess.TimeoutExpired:
        p.kill()
        rc = -1
    if code == 60 and rc == 0:
        ok("dap_continue_exit")
    else:
        fail("dap_continue_exit", f"code={code} rc={rc}")


def test_sandbox():
    src = TMP / "ret42.li"
    src.write_text("@entry(main)\npub fn main() -> i32 { return 42; }\n")
    bin42 = TMP / "ret42"
    r = run([LI, "build", "--no-cache", str(src), "-o", str(bin42)])
    if r.returncode != 0:
        fail("sandbox_prepare", r.stderr)
        return
    audit = TMP / "audit.jsonl"
    r1 = run([LI, "sandbox", "run", "--allow", "none", "--audit", str(audit), "--", str(bin42)])
    if r1.returncode == 42:
        ok("sandbox_allow_pure_binary")
    else:
        fail("sandbox_allow_pure_binary", f"rc={r1.returncode} err={r1.stderr!r}")
    events = [json.loads(l) for l in audit.read_text().splitlines() if l.strip()]
    if events and events[-1].get("caps") == "none" and events[-1].get("exit") == 42:
        ok("sandbox_audit")
    else:
        fail("sandbox_audit", str(events))
    r2 = run([LI, "sandbox", "run", "--allow", "none", "--", "/bin/true"])
    if r2.returncode == 1 and "LI-PERM-0001" in r2.stderr:
        ok("sandbox_deny_exec")
    else:
        fail("sandbox_deny_exec", f"rc={r2.returncode} err={r2.stderr!r}")
    r3 = run([LI, "sandbox", "run", "--allow", "read", "--", "/bin/true"])
    if r3.returncode == 0:
        ok("sandbox_allow_read_exec")
    else:
        fail("sandbox_allow_read_exec", f"rc={r3.returncode} err={r3.stderr!r}")
    # 纯 li 无限循环触发超时
    loop = TMP / "spin.li"
    loop.write_text("@entry(main)\npub fn main() -> i32 {\n    loop {}\n}\n")
    spin = TMP / "spin"
    rb = run([LI, "build", "--no-cache", str(loop), "-o", str(spin)])
    if rb.returncode == 0:
        r4 = run([LI, "sandbox", "run", "--allow", "none", "--timeout", "1", "--", str(spin)], timeout=10)
        if r4.returncode == 124 and "LI-PERM-0001" in r4.stderr:
            ok("sandbox_timeout")
        else:
            fail("sandbox_timeout", f"rc={r4.returncode} err={r4.stderr!r}")
    else:
        fail("sandbox_timeout_prepare", rb.stderr)


def test_bilingual():
    r = run([LI, "bilingual-check", "--root", str(ROOT)])
    if r.returncode == 0 and "public-api-aliases-and-doc-comments" in r.stdout:
        ok("bilingual_check_repo")
    else:
        fail("bilingual_check_repo", r.stdout[-300:] + r.stderr[-500:])
    # 构造缺少别名的负例仓库
    mini = TMP / "mini"
    (mini / "spec" / "zh-CN" / "diagnostics").mkdir(parents=True)
    (mini / "spec" / "en" / "diagnostics").mkdir(parents=True)
    (mini / "docs" / "zh-CN").mkdir(parents=True)
    (mini / "docs" / "en").mkdir(parents=True)
    (mini / "spec" / "zh-CN" / "diagnostics" / "codes.md").write_text("| `LI-TEST-0001` | 测试 |\n")
    (mini / "spec" / "en" / "diagnostics" / "codes.md").write_text("| `LI-TEST-0001` | test |\n")
    (mini / "docs" / "zh-CN" / "a.md").write_text("# 中文\n")
    (mini / "docs" / "en" / "a.md").write_text("# English\n")
    pkg = mini / "libs" / "system" / "fs" / "li_mini"
    (pkg / "src").mkdir(parents=True)
    (pkg / "docs").mkdir(parents=True)
    (pkg / "li.toml").write_text('manifest-version = 1\nedition = "2026"\n\n[package]\nname = "li_mini"\nversion = "0.1.0"\nlicense = "MIT"\n\n[lib]\npath = "src/lib.li"\n')
    (pkg / "src" / "lib.li").write_text("pub fn f(x: i32) -> i32 {\n    return x;\n}\n")
    (pkg / "docs" / "zh-CN.md").write_text("中文\n")
    (pkg / "docs" / "en.md").write_text("English\n")
    r2 = run([LI, "bilingual-check", "--root", str(mini)])
    if r2.returncode == 1 and "LI-BILINGUAL-0002" in r2.stderr:
        ok("bilingual_check_missing_alias")
    else:
        fail("bilingual_check_missing_alias", f"rc={r2.returncode} err={r2.stderr[-300:]!r}")


def test_standalone_tools():
    base = Path(LI).parent
    names = ["li-fmt", "li-lint", "li-doc", "li-lsp", "li-dap"]
    missing = [n for n in names if not (base / n).is_file()]
    if missing:
        fail("standalone_tool_binaries", f"missing: {missing}")
        return
    ok("standalone_tool_binaries")
    bad = TMP / "tool_bad.li"
    bad.write_text("@entry(main)\npub fn main()->i32{\nlet x:i32=1+2;\nlet y:i32=3;\nreturn x;\n}\n")
    r = run([str(base / "li-fmt"), "--check", str(bad)])
    if r.returncode == 1:
        ok("standalone_fmt")
    else:
        fail("standalone_fmt", f"rc={r.returncode} err={r.stderr!r}")
    r = run([str(base / "li-lint"), "--deny", str(bad)])
    if r.returncode == 1 and "LI-LINT-0004" in r.stderr:
        ok("standalone_lint")
    else:
        fail("standalone_lint", f"rc={r.returncode} err={r.stderr!r}")
    good = TMP / "tool_good.li"
    good.write_text("/// @zh-CN 公开函数。\n/// @en Public function.\n@bilingual(\"公开函数\")\npub fn helper(x: i32) -> i32 {\n    return x;\n}\n\n@entry(main)\npub fn main() -> i32 {\n    return helper(0);\n}\n")
    r = run([str(base / "li-doc"), str(good)])
    if r.returncode == 0 and "helper" in r.stdout:
        ok("standalone_doc")
    else:
        fail("standalone_doc", f"rc={r.returncode} out={r.stdout!r} err={r.stderr!r}")


def main():
    tests = [test_fmt, test_lint, test_doc, test_lsp, test_dap, test_sandbox,
             test_bilingual, test_standalone_tools]
    for t in tests:
        try:
            t()
        except Exception as exc:
            fail(t.__name__, f"exception: {exc}")
    print(f"tools suite: {passed} passed, {failed} failed")
    shutil.rmtree(TMP, ignore_errors=True)
    return 0 if failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
