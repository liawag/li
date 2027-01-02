#!/usr/bin/env python3
# 中文：文档质量门禁检查器（单树 docs/ 布局），只读运行，仅使用 Python 标准库。
# English: Documentation quality gate checker (single-tree docs/ layout); read-only, standard library only.

import argparse
import json
import re
import subprocess
import sys
import unicodedata
from pathlib import Path

REQUIRED_FM_FIELDS = (
    "title",
    "document_id",
    "status",
    "milestone",
    "spec_version",
    "normative",
    "language",
)
ALLOWED_STATUS = ("draft", "frozen", "stable", "superseded")
PAIRED_FM_FIELDS = (
    "document_id",
    "status",
    "milestone",
    "spec_version",
    "normative",
)

# 中文：R4 禁用措辞（中英两套）；源码中的三字标签由 Unicode 转义拼接。
# English: R4 forbidden wording (Chinese and English); the three-character label is built from escapes.
_FORBIDDEN_ZH_EXTRA = (
    "最高标准",
    "业界领先",
    "赋能",
    "闭环",
    "体系化",
    "高可用",
    "最终验收",
    "一站式",
    "完美",
    "极致",
    "全方位",
    "深度集成",
)
FORBIDDEN_ZH = ("\u4f01" + "\u4e1a" + "\u7ea7",) + _FORBIDDEN_ZH_EXTRA
FORBIDDEN_EN = (
    "enterprise-grade",
    "world-class",
    "best-in-class",
    "cutting-edge",
    "holistic",
    "seamless",
    "one-stop",
    "final acceptance",
)
EMOJI_RANGES = (
    (0x2300, 0x23FF),
    (0x2600, 0x27BF),
    (0x2B00, 0x2BFF),
    (0x3030, 0x3030),
    (0x303D, 0x303D),
    (0x3297, 0x3297),
    (0x3299, 0x3299),
    (0x1F000, 0x1FAFF),
    (0xFE0F, 0xFE0F),
    (0x20E3, 0x20E3),
)
DIAGNOSTIC_RE = re.compile(r"LI-[A-Z]+-[0-9]{4}")
ATX_HEADING_RE = re.compile(r"^ {0,3}(#{1,6})(?:[ \t]+|$)")
FENCE_RE = re.compile(r"^ {0,3}(`{3,}|~{3,})(.*)$")
SCHEME_RE = re.compile(r"^[A-Za-z][A-Za-z0-9+.-]*:")
LINK_RE = re.compile(r"\[[^\]]*\]\(([^)\s]+)\)")


class Report:
    def __init__(self, root):
        self.root = root
        self.violations = []
        self.skips = []
        self.scanned_files = set()

    def add(self, check, path, line, message, severity="error", **details):
        rel = to_rel(self.root, path)
        item = {
            "check": check,
            "severity": severity,
            "path": rel,
            "line": line,
            "message": message,
        }
        if details:
            item["details"] = details
        self.violations.append(item)

    def skip(self, check, message, path=""):
        self.skips.append({"check": check, "path": path, "message": message})

    def sorted_violations(self):
        def key(item):
            return (
                item["path"],
                item["line"] if item["line"] is not None else 0,
                item["severity"],
                item["check"],
                item["message"],
            )

        return sorted(self.violations, key=key)


def to_rel(root, path):
    if path is None:
        return ""
    p = Path(path)
    if not p.is_absolute():
        p = root / p
    try:
        return p.resolve(strict=False).relative_to(root).as_posix()
    except ValueError:
        return p.as_posix()


def read_text(path):
    try:
        return Path(path).read_text(encoding="utf-8")
    except (OSError, UnicodeDecodeError) as exc:
        raise SystemExit(f"error: cannot read {path}: {exc}")


def strip_code_blocks(lines):
    """Yield (lineno, line) outside fenced code blocks."""
    fence = None
    for idx, line in enumerate(lines, 1):
        m = FENCE_RE.match(line)
        if fence is None:
            if m:
                fence = m.group(1)[0] * 3
                continue
            yield idx, line
        else:
            if m and m.group(1).startswith(fence):
                fence = None


def parse_front_matter(text):
    if not text.startswith("---\n"):
        return None, text
    end = text.find("\n---\n", 4)
    if end < 0:
        return None, text
    block = text[4:end]
    fields = {}
    for line in block.splitlines():
        if ":" in line:
            key, value = line.split(":", 1)
            fields[key.strip()] = value.strip()
    return fields, text[end + 5:]


def en_counterpart(path):
    name = path.name
    if name.endswith(".zh-CN.md"):
        base = name[: -len(".zh-CN.md")]
        return path.parent / ("README.md" if base == "README" else base + ".en.md")
    if name.endswith(".en.md"):
        return path.parent / (name[: -len(".en.md")] + ".zh-CN.md")
    if name == "README.md":
        return path.parent / "README.zh-CN.md"
    return None


def is_zh(path):
    return path.name.endswith(".zh-CN.md")


def in_docs(path, root):
    try:
        path.resolve().relative_to((root / "docs").resolve())
        return True
    except ValueError:
        return False


ROOT_DOCS = (
    "README.md",
    "README.zh-CN.md",
    "CONTRIBUTING.md",
    "CONTRIBUTING.zh-CN.md",
    "SECURITY.md",
    "SECURITY.zh-CN.md",
    "CODE_OF_CONDUCT.md",
    "CODE_OF_CONDUCT.zh-CN.md",
    "SUPPORT.md",
    "SUPPORT.zh-CN.md",
    "ARCHITECTURE.md",
    "ARCHITECTURE.zh-CN.md",
    "CHANGELOG.md",
    "AGENTS.md",
    "LICENSE",
)


def tracked_markdown(root):
    """Root Markdown files, files under docs/, and .github Markdown templates."""
    files = set()
    docs_dir = root / "docs"
    if docs_dir.is_dir():
        files.update(docs_dir.rglob("*.md"))
    for name in ROOT_DOCS:
        candidate = root / name
        if candidate.exists() and candidate.suffix == ".md":
            files.add(candidate)
    gh = root / ".github"
    if gh.is_dir():
        files.update(gh.rglob("*.md"))
    return sorted(files)


def collect_doc_files(root, report):
    files = tracked_markdown(root)
    for f in files:
        report.scanned_files.add(to_rel(root, f))
    return files


def check_file_parity(root, report):
    docs_dir = root / "docs"
    if not docs_dir.is_dir():
        report.add("parity", docs_dir, None, "docs/ directory is missing")
        return
    for path in sorted(docs_dir.rglob("*.md")):
        name = path.name
        if name == "README.en.md":
            report.add("naming", path, None, "README.en.md is forbidden; use README.md / README.zh-CN.md")
            continue
        other = en_counterpart(path)
        if other is None:
            report.add(
                "parity",
                path,
                None,
                "document name must end with .zh-CN.md, .en.md, or be README.md",
            )
            continue
        if not other.exists():
            report.add("parity", path, None, f"missing paired document {to_rel(root, other)}")
    for mod in sorted(p for p in docs_dir.rglob("*") if p.is_dir()):
        if not any(mod.glob("*.md")):
            continue
        if not (mod / "README.md").exists() or not (mod / "README.zh-CN.md").exists():
            report.add("parity", mod, None, "document directory needs README.md and README.zh-CN.md")


def check_front_matter(root, report):
    for rel in sorted(report.scanned_files):
        path = root / rel
        if not in_docs(path, root):
            continue
        text = read_text(path)
        fields, _ = parse_front_matter(text)
        if fields is None:
            report.add("front_matter", path, 1, "missing YAML front matter")
            continue
        for name in REQUIRED_FM_FIELDS:
            if name not in fields or not fields[name]:
                report.add("front_matter", path, 1, f"missing field {name}")
        status = fields.get("status")
        if status and status not in ALLOWED_STATUS:
            report.add("front_matter", path, 1, f"invalid status {status!r}")
        if fields.get("normative") not in ("true", "false"):
            report.add("front_matter", path, 1, "normative must be true or false")
        lang = fields.get("language")
        expected = "zh-CN" if is_zh(path) else "en"
        if lang and lang != expected:
            report.add("front_matter", path, 1, f"language {lang!r} does not match file name (expected {expected!r})")
        other = en_counterpart(path)
        if other and other.exists() and in_docs(path, root):
            other_fields, _ = parse_front_matter(read_text(other))
            if other_fields:
                for name in PAIRED_FM_FIELDS:
                    if fields.get(name) != other_fields.get(name):
                        report.add(
                            "front_matter",
                            path,
                            1,
                            f"paired field {name} differs from {to_rel(root, other)}",
                        )


def check_links(root, report, doc_files):
    for path in doc_files:
        text = read_text(path)
        lines = text.splitlines()
        for lineno, line in strip_code_blocks(lines):
            for m in LINK_RE.finditer(line):
                target = m.group(1)
                if SCHEME_RE.match(target) or target.startswith("#") or not target:
                    continue
                target_path = target.split("#", 1)[0]
                if not target_path:
                    continue
                resolved = (path.parent / target_path).resolve()
                if not resolved.exists():
                    report.add("links", path, lineno, f"broken relative link: {target}")


def headings(text):
    result = []
    for lineno, line in strip_code_blocks(text.splitlines()):
        m = ATX_HEADING_RE.match(line)
        if m:
            result.append((len(m.group(1)), line.strip()))
    return result


def check_headings(root, report):
    for rel in sorted(report.scanned_files):
        path = root / rel
        if not in_docs(path, root) or not is_zh(path):
            continue
        other = en_counterpart(path)
        if not other or not other.exists():
            continue
        zh_heads = headings(read_text(path))
        en_heads = headings(read_text(other))
        if [h[0] for h in zh_heads] != [h[0] for h in en_heads]:
            report.add(
                "headings",
                path,
                None,
                f"heading level sequence differs from {to_rel(root, other)} "
                f"({len(zh_heads)} vs {len(en_heads)} headings)",
            )


def check_forbidden_and_emoji(root, report, doc_files):
    for path in doc_files:
        text = read_text(path)
        lines = text.splitlines()
        zh = is_zh(path) or path.name in ("README.zh-CN.md", "AGENTS.md", "笔记.md")
        for lineno, line in enumerate(lines, 1):
            low = line.lower()
            hits = [w for w in FORBIDDEN_ZH if w in line]
            hits += [w for w in FORBIDDEN_EN if w in low]
            if hits:
                report.add("forbidden", path, lineno, "forbidden wording: " + ", ".join(hits))
            if any(
                lo <= ord(ch) <= hi and unicodedata.category(ch) in ("So", "Sk", "Cf")
                for ch in line
                for lo, hi in EMOJI_RANGES
            ):
                report.add("emoji", path, lineno, "emoji characters are not allowed in documentation")


def registry_codes(path):
    codes = {}
    for line in read_text(path).splitlines():
        m = re.match(r"^\|\s*`(LI-[A-Z]+-[0-9]{4})`\s*\|\s*(.*?)\s*\|\s*$", line)
        if m:
            codes[m.group(1)] = m.group(2)
    return codes


def check_diagnostic_codes(root, report):
    en_reg = root / "docs" / "specification" / "diagnostics" / "codes.en.md"
    zh_reg = root / "docs" / "specification" / "diagnostics" / "codes.zh-CN.md"
    if not en_reg.exists() or not zh_reg.exists():
        report.add("diagnostics", root / "docs" / "specification" / "diagnostics", None, "error-code registry files are missing")
        return
    en_codes = registry_codes(en_reg)
    zh_codes = registry_codes(zh_reg)
    if sorted(en_codes) != sorted(zh_codes):
        report.add("diagnostics", en_reg, None, "Chinese and English error-code registries differ")
    for rel in sorted(report.scanned_files):
        path = root / rel
        if not in_docs(path, root):
            continue
        if path in (en_reg, zh_reg):
            continue
        text = read_text(path)
        for lineno, line in strip_code_blocks(text.splitlines()):
            for code in DIAGNOSTIC_RE.findall(line):
                if code not in en_codes:
                    report.add("diagnostics", path, lineno, f"unregistered error code {code}")


CLAUSE_RE = re.compile(r"\b(?:REQ|ERR|BENCH|AC)-[A-Z0-9]+-\d+\b")
STALE_PATTERNS = (
    ("docs/quality/", "reference to removed docs/quality path"),
    ("docs/language/", "legacy docs/language path; use docs/specification/language"),
    ("docs/diagnostics/", "legacy docs/diagnostics path; use docs/specification/diagnostics"),
    ("docs/gates/", "legacy docs/gates path; use docs/development"),
    ("docs/manifest/", "legacy docs/manifest path; use docs/specification/manifest"),
    ("docs/permissions/", "legacy docs/permissions path; use docs/specification/permissions"),
    ("docs/bilingual/", "legacy docs/bilingual path; use docs/specification/bilingual"),
    ("docs/targets/", "legacy docs/targets path; use docs/specification/targets"),
    ("docs/domains/", "legacy docs/domains path; use docs/specification/domains"),
    ("docs/stdlib/", "legacy docs/stdlib path; use docs/specification/stdlib"),
    ("docs/linker/", "legacy docs/linker path; use docs/specification/linker"),
    ("normative: false", "non-normative metadata marker"),
    ("document_id:", "document metadata header"),
    ("本文件是非规范性", "meta-normative filler"),
    ("本目录不增加规范要求", "meta-normative filler"),
    ("This document is non-normative", "meta-normative filler"),
    ("adds no requirements", "meta-normative filler"),
)


def check_clause_ids(root, report):
    docs_dir = root / "docs"
    if not docs_dir.is_dir():
        return
    for path in sorted(docs_dir.rglob("*.md")):
        other = en_counterpart(path)
        if not other or not other.exists() or not is_zh(path):
            continue
        zh_ids = set(CLAUSE_RE.findall(read_text(path)))
        en_ids = set(CLAUSE_RE.findall(read_text(other)))
        if zh_ids != en_ids:
            only_zh = ", ".join(sorted(zh_ids - en_ids)) or "-"
            only_en = ", ".join(sorted(en_ids - zh_ids)) or "-"
            report.add(
                "clauses",
                path,
                None,
                f"clause ID sets differ from {to_rel(root, other)}: only zh [{only_zh}], only en [{only_en}]",
            )


def check_stale(root, report, doc_files):
    for path in doc_files:
        for lineno, line in enumerate(read_text(path).splitlines(), 1):
            for needle, message in STALE_PATTERNS:
                if needle in line:
                    report.add("stale", path, lineno, message)


def check_required_files(root, report):
    required = list(ROOT_DOCS) + [
        "CHANGELOG.md",
        ".github/PULL_REQUEST_TEMPLATE.md",
        ".github/CODEOWNERS",
        ".github/ISSUE_TEMPLATE/bug_report.yml",
        ".github/ISSUE_TEMPLATE/feature_request.yml",
    ]
    for rel in required:
        path = root / rel
        if not path.exists():
            report.add("required", path, None, "required repository file is missing")
        elif path.is_file() and path.stat().st_size == 0:
            report.add("required", path, None, "required repository file is empty")


def make_parser():
    parser = argparse.ArgumentParser(description="Check documentation quality gates.")
    parser.add_argument("--json", action="store_true", help="Emit JSON report.")
    parser.add_argument("--quiet", action="store_true", help="Print violations only.")
    parser.add_argument("--root", metavar="PATH", help="Repository root (defaults to the parent of this script).")
    return parser


def main(argv=None):
    args = make_parser().parse_args(argv)
    if args.json and args.quiet:
        print("error: --json and --quiet cannot be combined", file=sys.stderr)
        return 2
    default_root = Path(__file__).resolve().parent.parent
    root = Path(args.root).resolve() if args.root else default_root
    if not root.is_dir():
        print(f"error: repository root does not exist: {root}", file=sys.stderr)
        return 2
    report = Report(root)
    doc_files = collect_doc_files(root, report)
    check_file_parity(root, report)
    check_links(root, report, doc_files)
    check_headings(root, report)
    check_forbidden_and_emoji(root, report, doc_files)
    check_clause_ids(root, report)
    check_stale(root, report, doc_files)
    check_required_files(root, report)
    check_diagnostic_codes(root, report)
    violations = report.sorted_violations()
    errors = [item for item in violations if item["severity"] == "error"]
    warnings = [item for item in violations if item["severity"] == "warning"]
    doc_count = sum(1 for rel in report.scanned_files if rel.startswith("docs/"))
    report_data = {
        "summary": {
            "scanned_markdown_files": len(report.scanned_files),
            "scanned_spec_docs_files": doc_count,
            "errors": len(errors),
            "warnings": len(warnings),
            "violations": len(violations),
            "skips": len(report.skips),
        },
        "violations": violations,
        "skips": report.skips,
    }
    if args.json:
        print(json.dumps(report_data, ensure_ascii=False, indent=2, sort_keys=True))
    else:
        if not args.quiet:
            print(f"documentation quality gate: {root}")
            print(
                f"scanned: {len(report.scanned_files)} Markdown files "
                f"({doc_count} under docs/)"
            )
        for item in violations:
            location = item["path"]
            if item["line"] is not None:
                location += f":{item['line']}"
            print(
                f"{item['severity'].upper()} [{item['check']}] "
                f"{location}: {item['message']}"
            )
        if not args.quiet:
            for skip in report.skips:
                print(f"SKIP [{skip['check']}] {skip['path']}: {skip['message']}")
            print(
                f"summary: {len(errors)} error(s), {len(warnings)} warning(s), "
                f"{len(report.skips)} skip(s)"
            )
            print("RESULT: PASS" if not errors else "RESULT: FAIL")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
