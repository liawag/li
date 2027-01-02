#!/usr/bin/env python3
# 中文：文档质量门禁检查器，只读运行，仅使用 Python 标准库。
# English: Documentation quality gate checker; read-only and standard-library-only.

import argparse
import json
import re
import subprocess
import sys
import unicodedata
from pathlib import Path
from urllib.parse import unquote

# 中文：所有检查项的可接受元数据值与模式集中定义。
# English: Accepted metadata values and patterns for all checks are defined here.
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
DIAGNOSTIC_RE = re.compile(r"LI-[A-Z]+-[0-9]{4}")
ATX_HEADING_RE = re.compile(r"^ {0,3}(#{1,6})(?:[ \t]+|$)")
FENCE_RE = re.compile(r"^ {0,3}(`{3,}|~{3,})(.*)$")
REFERENCE_LINK_RE = re.compile(r"^ {0,3}\[[^\]]+\]:[ \t]*(<[^>]+>|\S+)")
PAIR_MARKER_RE = re.compile(
    r"<!--\s*(?:li-)?(?:doc-)?pair(?:\s+id)?\s*:\s*([^>]+?)\s*-->",
    re.IGNORECASE,
)
SCHEME_RE = re.compile(r"^[A-Za-z][A-Za-z0-9+.-]*:")

# 中文：通过 Unicode 转义拼接构造 R4 禁止的营销标签，源码中不出现该三字连写。
# English: Build the R4 forbidden marketing label from Unicode escapes so the source contains no literal three-character run.
FORBIDDEN_LABEL = "\u4f01" + "\u4e1a" + "\u7ea7"

# 中文：常见 Emoji 码点范围；用于拒绝文档与规范中的 Emoji 字符。
# English: Common Emoji code point ranges used to reject Emoji characters in docs and specs.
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


class Report:
    # 中文：收集违规项、跳过项和扫描计数。
    # English: Collect violations, skips, and scan counters.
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
        self.skips.append(
            {
                "check": check,
                "path": path,
                "message": message,
            }
        )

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
    # 中文：将路径转换为相对仓库根的 POSIX 形式。
    # English: Convert a path to a repository-root-relative POSIX form.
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
    # 中文：以 UTF-8 读取文本；无法解码时抛出异常由调用方报告。
    # English: Read UTF-8 text; decode errors are raised for the caller to report.
    return path.read_text(encoding="utf-8")


def split_front_matter(text):
    # 中文：解析简单 YAML 头部，返回字段、字段行号、正文起始行与解析错误。
    # English: Parse the simple YAML header, returning fields, field lines, body start line, and parse errors.
    lines = text.splitlines()
    if not lines or lines[0].strip() != "---":
        return {}, {}, 0, ["missing opening front matter delimiter '---' at line 1"]
    fields = {}
    field_lines = {}
    errors = []
    closing = None
    for index in range(1, len(lines)):
        raw = lines[index]
        if raw.strip() == "---":
            closing = index + 1
            break
        stripped = raw.strip()
        if not stripped or stripped.startswith("#"):
            continue
        if ":" not in raw:
            errors.append(f"invalid front matter line {index + 1}: expected 'key: value'")
            continue
        key, value = raw.split(":", 1)
        key = key.strip()
        value = value.strip()
        if len(value) >= 2 and value[0] == value[-1] and value[0] in ("'", '"'):
            value = value[1:-1]
        if not key:
            errors.append(f"invalid front matter line {index + 1}: empty key")
            continue
        if key in fields:
            errors.append(f"duplicate front matter field '{key}' at line {index + 1}")
            continue
        fields[key] = value
        field_lines[key] = index + 1
    if closing is None:
        errors.append("missing closing front matter delimiter '---'")
        return fields, field_lines, 0, errors
    return fields, field_lines, closing, errors


def iter_lines_outside_fences(text, skip_lines=0):
    # 中文：逐行产出围栏代码块之外的文本及其原始行号。
    # English: Yield lines outside fenced code blocks together with original line numbers.
    lines = text.splitlines()
    fence_char = None
    fence_len = 0
    for index, line in enumerate(lines, 1):
        if index <= skip_lines:
            continue
        match = FENCE_RE.match(line)
        if match:
            marker = match.group(1)
            rest = match.group(2)
            if fence_char is None:
                if marker[0] == "`" and "`" in rest:
                    pass
                else:
                    fence_char = marker[0]
                    fence_len = len(marker)
                    continue
            elif marker[0] == fence_char and len(marker) >= fence_len and not rest.strip():
                fence_char = None
                fence_len = 0
                continue
        if fence_char is not None:
            continue
        yield index, line


def mask_inline_code(line):
    # 中文：将行内代码片段替换为空格，防止其中的链接/标题被误解析。
    # English: Replace inline code spans with spaces so links/headings inside them are not parsed.
    chars = list(line)
    length = len(line)
    index = 0
    while index < length:
        if line[index] != "`":
            index += 1
            continue
        end_open = index
        while end_open < length and line[end_open] == "`":
            end_open += 1
        tick_count = end_open - index
        cursor = end_open
        closing_end = None
        while cursor < length:
            if line[cursor] == "`":
                run_end = cursor
                while run_end < length and line[run_end] == "`":
                    run_end += 1
                if run_end - cursor == tick_count:
                    closing_end = run_end
                    break
                cursor = run_end
            else:
                cursor += 1
        if closing_end is None:
            index = end_open
        else:
            for pos in range(index, closing_end):
                chars[pos] = " "
            index = closing_end
    return "".join(chars)


def extract_links_from_line(line):
    # 中文：从一行 Markdown 中提取行内链接、图片与引用定义的目标。
    # English: Extract targets of inline links, images, and reference definitions from one Markdown line.
    masked = mask_inline_code(line)
    targets = []
    search_from = 0
    while True:
        marker = masked.find("](", search_from)
        if marker == -1:
            break
        if masked.rfind("[", 0, marker) == -1:
            search_from = marker + 2
            continue
        cursor = marker + 2
        depth = 1
        escaped = False
        end = None
        while cursor < len(masked):
            char = masked[cursor]
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif char == "(":
                depth += 1
            elif char == ")":
                depth -= 1
                if depth == 0:
                    end = cursor
                    break
            cursor += 1
        if end is None:
            search_from = marker + 2
            continue
        inner = masked[marker + 2 : end].strip()
        search_from = end + 1
        if not inner:
            continue
        if inner.startswith("<"):
            close = inner.find(">")
            if close != -1:
                target = inner[1:close].strip()
            else:
                target = inner
        else:
            target = re.split(r"\s+", inner, maxsplit=1)[0].strip()
        if target:
            targets.append(target)
    ref = REFERENCE_LINK_RE.match(masked)
    if ref:
        raw = ref.group(1).strip()
        if raw.startswith("<") and raw.endswith(">"):
            raw = raw[1:-1]
        if raw:
            targets.append(raw)
    return targets


def is_optional_root_doc(rel_path):
    # 中文：判断是否为可忽略的笔记/交接文档路径。
    # English: Return whether a path is an optional notes/handover document.
    name = Path(rel_path).name.lower()
    return name in ("笔记.md", "交接文档.md") or "handover" in name


def tracked_markdown_files(root):
    # 中文：读取 Git 跟踪的 Markdown 列表；非 Git 环境返回空集合。
    # English: Read Git-tracked Markdown paths; return an empty set outside Git.
    try:
        proc = subprocess.run(
            ["git", "-C", str(root), "ls-files", "-z", "--", "*.md"],
            check=False,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
        )
    except OSError:
        return set()
    if proc.returncode != 0:
        return set()
    output = proc.stdout.decode("utf-8", errors="surrogateescape")
    return {item for item in output.split("\0") if item}


def collect_doc_files(root, report):
    # 中文：收集规范/文档树以及跟踪的根级 Markdown，忽略未跟踪或缺失的笔记/交接文档。
    # English: Collect spec/docs trees plus tracked root Markdown, ignoring untracked or missing notes/handover files.
    spec_docs = []
    for base in ("spec", "docs"):
        for lang in ("zh-CN", "en"):
            tree = root / base / lang
            if tree.is_dir():
                spec_docs.extend(sorted(tree.rglob("*.md")))
    tracked = tracked_markdown_files(root)
    doc_files = list(spec_docs)
    seen = {path.resolve() for path in doc_files}
    for rel in sorted(tracked):
        path = root / rel
        if not path.is_file():
            continue
        if is_optional_root_doc(rel) and rel not in tracked:
            continue
        if path.resolve() not in seen:
            doc_files.append(path)
            seen.add(path.resolve())
    if not tracked:
        for name in ("README.md", "README.zh-CN.md", "AGENTS.md"):
            path = root / name
            if path.is_file() and path.resolve() not in seen:
                doc_files.append(path)
                seen.add(path.resolve())
    for path in doc_files:
        report.scanned_files.add(to_rel(root, path))
    return doc_files


def collect_spec_docs_tree(root):
    # 中文：仅返回 spec 与 docs 两棵语言树中的 Markdown 文件。
    # English: Return only Markdown files in the spec and docs language trees.
    files = []
    for base in ("spec", "docs"):
        for lang in ("zh-CN", "en"):
            tree = root / base / lang
            if tree.is_dir():
                files.extend(sorted(tree.rglob("*.md")))
    return files


def check_file_parity(root, report):
    # 中文：检查 spec 与 docs 的中英文文件集合一一对应。
    # English: Check one-to-one file sets between Chinese and English trees under spec and docs.
    for base in ("spec", "docs"):
        zh_root = root / base / "zh-CN"
        en_root = root / base / "en"
        zh_files = {}
        en_files = {}
        if zh_root.is_dir():
            for path in sorted(zh_root.rglob("*.md")):
                zh_files[path.relative_to(zh_root).as_posix()] = path
        if en_root.is_dir():
            for path in sorted(en_root.rglob("*.md")):
                en_files[path.relative_to(en_root).as_posix()] = path
        only_zh = sorted(set(zh_files) - set(en_files))
        only_en = sorted(set(en_files) - set(zh_files))
        for rel in only_zh:
            report.add(
                "bilingual-pairs",
                zh_files[rel],
                None,
                f"missing paired English file {base}/en/{rel}",
                expected=f"{base}/en/{rel}",
            )
        for rel in only_en:
            report.add(
                "bilingual-pairs",
                en_files[rel],
                None,
                f"missing paired Chinese file {base}/zh-CN/{rel}",
                expected=f"{base}/zh-CN/{rel}",
            )


def check_front_matter(root, report):
    # 中文：检查规范/文档元数据完整、取值合法、语言与目录一致，并比较成对字段。
    # English: Check docs/spec metadata completeness, allowed values, language-to-tree match, and paired field equality.
    tree_files = collect_spec_docs_tree(root)
    parsed = {}
    for path in tree_files:
        rel = to_rel(root, path)
        try:
            text = read_text(path)
        except UnicodeDecodeError as exc:
            report.add("front-matter", path, 1, f"file is not valid UTF-8: {exc}")
            continue
        fields, field_lines, body_start, errors = split_front_matter(text)
        parsed[rel] = (path, fields, field_lines, body_start, errors)
        for error in errors:
            report.add("front-matter", path, 1, error)
        if not fields and errors and any("missing opening" in error for error in errors):
            continue
        for field in REQUIRED_FM_FIELDS:
            if field not in fields:
                report.add("front-matter", path, 1, f"missing required front matter field '{field}'")
            elif fields[field] == "":
                report.add(
                    "front-matter",
                    path,
                    field_lines.get(field),
                    f"empty required front matter field '{field}'",
                )
        status = fields.get("status")
        if status is not None and status != "" and status not in ALLOWED_STATUS:
            report.add(
                "front-matter",
                path,
                field_lines.get("status"),
                f"invalid status '{status}'; allowed: {', '.join(ALLOWED_STATUS)}",
            )
        normative = fields.get("normative")
        if normative is not None and normative != "" and normative not in ("true", "false"):
            report.add(
                "front-matter",
                path,
                field_lines.get("normative"),
                f"invalid normative value '{normative}'; expected 'true' or 'false'",
            )
        expected_language = path.relative_to(root).parts[1]
        language = fields.get("language")
        if language is not None and language != "" and language != expected_language:
            report.add(
                "front-matter",
                path,
                field_lines.get("language"),
                f"language '{language}' does not match tree '{expected_language}'",
            )
    for base in ("spec", "docs"):
        zh_root = root / base / "zh-CN"
        en_root = root / base / "en"
        if not zh_root.is_dir() or not en_root.is_dir():
            continue
        for zh_path in sorted(zh_root.rglob("*.md")):
            rel = zh_path.relative_to(zh_root).as_posix()
            en_path = en_root / rel
            if not en_path.is_file():
                continue
            zh_rel = to_rel(root, zh_path)
            en_rel = to_rel(root, en_path)
            if zh_rel not in parsed or en_rel not in parsed:
                continue
            _, zh_fields, zh_lines, _, zh_errors = parsed[zh_rel]
            _, en_fields, en_lines, _, en_errors = parsed[en_rel]
            if zh_errors or en_errors:
                continue
            for field in PAIRED_FM_FIELDS:
                if field not in zh_fields or field not in en_fields:
                    continue
                if zh_fields[field] != en_fields[field]:
                    report.add(
                        "front-matter",
                        zh_path,
                        zh_lines.get(field, 1),
                        f"paired front matter field '{field}' differs: "
                        f"zh-CN={zh_fields[field]!r}, en={en_fields[field]!r} ({en_rel})",
                        other_path=en_rel,
                        other_line=en_lines.get(field, 1),
                    )


def check_links(root, report, doc_files):
    # 中文：检查文档中的仓库内相对链接是否解析到仓库内的存在路径。
    # English: Check that repository-relative Markdown links resolve to existing paths inside the repository.
    root_resolved = root.resolve()
    for path in doc_files:
        rel = to_rel(root, path)
        try:
            text = read_text(path)
        except UnicodeDecodeError:
            continue
        _, _, body_start, _ = split_front_matter(text)
        for line_no, line in iter_lines_outside_fences(text, skip_lines=body_start):
            for raw_target in extract_links_from_line(line):
                target = raw_target.strip()
                if not target or target.startswith("#") or target.startswith("//"):
                    continue
                if SCHEME_RE.match(target):
                    continue
                target_no_fragment = target.split("#", 1)[0].split("?", 1)[0]
                if not target_no_fragment:
                    continue
                decoded = unquote(target_no_fragment)
                if decoded.startswith("/"):
                    candidate = root / decoded.lstrip("/")
                else:
                    candidate = path.parent / decoded
                try:
                    resolved = candidate.resolve(strict=False)
                except OSError:
                    resolved = candidate
                try:
                    resolved.relative_to(root_resolved)
                    inside = True
                except ValueError:
                    inside = False
                target_rel = to_rel(root, candidate)
                if not inside:
                    report.add(
                        "dead-link",
                        path,
                        line_no,
                        f"relative link escapes repository: {raw_target}",
                        target=raw_target,
                    )
                    continue
                if not resolved.exists():
                    if is_optional_root_doc(target_rel):
                        continue
                    report.add(
                        "dead-link",
                        path,
                        line_no,
                        f"dead relative link: {raw_target}",
                        target=raw_target,
                        resolved=to_rel(root, resolved),
                    )


def extract_headings(text):
    # 中文：提取正文中的 ATX 标题深度与行号，忽略围栏代码块与元数据。
    # English: Extract ATX heading depths and line numbers from the body, ignoring fenced code blocks and front matter.
    _, _, body_start, _ = split_front_matter(text)
    headings = []
    for line_no, line in iter_lines_outside_fences(text, skip_lines=body_start):
        match = ATX_HEADING_RE.match(line)
        if match:
            headings.append((line_no, len(match.group(1))))
    return headings


def extract_pair_marker(text):
    # 中文：查找可选的成对标记 `<!-- doc-pair: id -->`，返回其值与行号。
    # English: Find the optional pair marker `<!-- doc-pair: id -->` and return its value and line number.
    match = PAIR_MARKER_RE.search(text)
    if not match:
        return None, None
    line_no = text.count("\n", 0, match.start()) + 1
    return match.group(1).strip(), line_no


def check_headings(root, report):
    # 中文：检查成对文件中英文件的标题数量与深度序列一致，并在出现配对标记时校验其相等。
    # English: Check paired zh/en files have equal heading counts and depth sequences, and compare pair markers when present.
    for base in ("spec", "docs"):
        zh_root = root / base / "zh-CN"
        en_root = root / base / "en"
        if not zh_root.is_dir() or not en_root.is_dir():
            continue
        for zh_path in sorted(zh_root.rglob("*.md")):
            rel = zh_path.relative_to(zh_root).as_posix()
            en_path = en_root / rel
            if not en_path.is_file():
                continue
            try:
                zh_text = read_text(zh_path)
                en_text = read_text(en_path)
            except UnicodeDecodeError:
                continue
            zh_headings = extract_headings(zh_text)
            en_headings = extract_headings(en_text)
            max_len = max(len(zh_headings), len(en_headings))
            for index in range(max_len):
                zh_item = zh_headings[index] if index < len(zh_headings) else None
                en_item = en_headings[index] if index < len(en_headings) else None
                if zh_item and en_item and zh_item[1] == en_item[1]:
                    continue
                if zh_item and en_item:
                    report.add(
                        "heading-pair",
                        zh_path,
                        zh_item[0],
                        f"heading depth mismatch at heading #{index + 1}: "
                        f"zh-CN=H{zh_item[1]}, en=H{en_item[1]} "
                        f"({to_rel(root, en_path)}:{en_item[0]})",
                        other_path=to_rel(root, en_path),
                        other_line=en_item[0],
                        zh_depth=zh_item[1],
                        en_depth=en_item[1],
                    )
                elif zh_item:
                    report.add(
                        "heading-pair",
                        zh_path,
                        zh_item[0],
                        f"extra zh-CN heading #{index + 1} (H{zh_item[1]}) has no English counterpart "
                        f"in {to_rel(root, en_path)}",
                        other_path=to_rel(root, en_path),
                        other_line=None,
                    )
                elif en_item:
                    report.add(
                        "heading-pair",
                        en_path,
                        en_item[0],
                        f"extra English heading #{index + 1} (H{en_item[1]}) has no Chinese counterpart "
                        f"in {to_rel(root, zh_path)}",
                        other_path=to_rel(root, zh_path),
                        other_line=None,
                    )
            zh_marker, zh_line = extract_pair_marker(zh_text)
            en_marker, en_line = extract_pair_marker(en_text)
            if zh_marker is not None or en_marker is not None:
                if zh_marker != en_marker:
                    report.add(
                        "heading-pair",
                        zh_path,
                        zh_line or 1,
                        f"pair marker mismatch: zh-CN={zh_marker!r}, "
                        f"en={en_marker!r} ({to_rel(root, en_path)}:{en_line})",
                        other_path=to_rel(root, en_path),
                        other_line=en_line,
                    )


def check_forbidden_and_emoji(root, report, doc_files):
    # 中文：扫描 R4 禁止措辞，并检查规范/文档树中不含 Emoji 字符。
    # English: Scan for R4 forbidden wording and check spec/docs trees contain no Emoji characters.
    for path in doc_files:
        rel = to_rel(root, path)
        try:
            text = read_text(path)
        except UnicodeDecodeError:
            continue
        for line_no, line in enumerate(text.splitlines(), 1):
            count = line.count(FORBIDDEN_LABEL)
            if count:
                report.add(
                    "forbidden-wording",
                    path,
                    line_no,
                    f"forbidden marketing wording from AGENTS R4 occurs {count} time(s)",
                    occurrences=count,
                )
    for path in collect_spec_docs_tree(root):
        try:
            text = read_text(path)
        except UnicodeDecodeError:
            continue
        for line_no, line in enumerate(text.splitlines(), 1):
            bad = []
            for char in line:
                cp = ord(char)
                if any(low <= cp <= high for low, high in EMOJI_RANGES):
                    bad.append(f"U+{cp:04X}")
            if bad:
                uniq = sorted(set(bad))
                report.add(
                    "emoji",
                    path,
                    line_no,
                    "emoji character(s) are not allowed in docs/spec Markdown: " + ", ".join(uniq),
                    codepoints=uniq,
                )


def check_diagnostic_codes(root, report):
    # 中文：提取全部稳定诊断码，并确认它们同时登记在中英文错误码注册表中。
    # English: Extract all stable diagnostic codes and confirm they are registered in both Chinese and English registries.
    references = {}
    source_files = collect_spec_docs_tree(root)
    for path in source_files:
        try:
            text = read_text(path)
        except UnicodeDecodeError:
            continue
        rel = to_rel(root, path)
        for line_no, line in enumerate(text.splitlines(), 1):
            for match in DIAGNOSTIC_RE.finditer(line):
                code = match.group(0)
                references.setdefault(code, []).append(
                    {"path": rel, "line": line_no}
                )
    if not references:
        return
    registries = {
        "zh-CN": root / "spec" / "zh-CN" / "diagnostics" / "codes.md",
        "en": root / "spec" / "en" / "diagnostics" / "codes.md",
    }
    for language, registry in registries.items():
        if not registry.is_file():
            report.skip(
                "diagnostic-codes",
                f"skipped {language} registry check: {to_rel(root, registry)} is absent",
                to_rel(root, registry),
            )
            continue
        try:
            registry_text = read_text(registry)
        except UnicodeDecodeError:
            report.add(
                "diagnostic-codes",
                registry,
                1,
                f"{language} diagnostic registry is not valid UTF-8",
            )
            continue
        registered = set(DIAGNOSTIC_RE.findall(registry_text))
        missing = sorted(set(references) - registered)
        for code in missing:
            refs = sorted(
                references[code],
                key=lambda item: (item["path"], item["line"]),
            )
            unique_refs = []
            seen = set()
            for ref in refs:
                key = (ref["path"], ref["line"])
                if key not in seen:
                    seen.add(key)
                    unique_refs.append(ref)
            first = unique_refs[0]
            reported_refs = ", ".join(
                f"{item['path']}:{item['line']}" for item in unique_refs[:5]
            )
            if len(unique_refs) > 5:
                reported_refs += f" (+{len(unique_refs) - 5} more)"
            report.add(
                "diagnostic-codes",
                root / first["path"],
                first["line"],
                f"diagnostic code {code} is referenced but not registered in "
                f"{to_rel(root, registry)}; references: {reported_refs}",
                code=code,
                registry=to_rel(root, registry),
                references=unique_refs,
            )


def make_parser():
    # 中文：构造命令行参数解析器。
    # English: Build the command-line argument parser.
    parser = argparse.ArgumentParser(
        description=(
            "Read-only documentation quality gate for the li repository "
            "(bilingual parity, front matter, links, headings, wording, Emoji, diagnostic codes)."
        )
    )
    parser.add_argument(
        "--json",
        action="store_true",
        help="Emit a machine-readable JSON report.",
    )
    parser.add_argument(
        "--quiet",
        action="store_true",
        help="Print only violation lines and no header or summary.",
    )
    parser.add_argument(
        "--root",
        metavar="PATH",
        help="Repository root (defaults to the parent directory of this script).",
    )
    return parser


def main(argv=None):
    # 中文：运行全部检查并返回 0（无错误）或 1（存在违规）；用法错误返回 2。
    # English: Run all checks and return 0 (no errors) or 1 (violations); usage errors return 2.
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
    check_front_matter(root, report)
    check_links(root, report, doc_files)
    check_headings(root, report)
    check_forbidden_and_emoji(root, report, doc_files)
    check_diagnostic_codes(root, report)
    violations = report.sorted_violations()
    errors = [item for item in violations if item["severity"] == "error"]
    warnings = [item for item in violations if item["severity"] == "warning"]
    spec_files = [
        rel for rel in report.scanned_files if rel.startswith("spec/") or rel.startswith("docs/")
    ]
    report_data = {
        "summary": {
            "scanned_markdown_files": len(report.scanned_files),
            "scanned_spec_docs_files": len(spec_files),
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
                f"({len(spec_files)} under spec/ and docs/)"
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
            if errors:
                print("RESULT: FAIL")
            else:
                print("RESULT: PASS")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
