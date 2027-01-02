---
title: Lexical Structure and Tokens
document_id: LI-SPEC-LANG-010
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# 01 Lexical Structure and Tokens

English | [简体中文](01-lexical.zh-CN.md)

## 1. Purpose and Non-Goals

This document specifies the lexical contract that maps li source text to a token stream: source encoding and newlines, whitespace and comments, identifiers, keywords, lifetimes and labels, literals, punctuation and operators, attribute entry syntax, and lexical error reporting. The lexer operates with a given "script mode" flag, and its output is the token sequence consumed by `02-grammar`.

- **Scope**: decoding and validation of the source byte sequence, tokenization and maximal munch, unified token kinds for bilingual keywords, lexical forms and escapes of literals, and lexical diagnostic codes with their reporting policy.
- **Non-goals**: syntactic structure and precedence (see `02-grammar`), Unicode normalization of text other than identifiers, type checking and constant range checking (see `03-types` and `09-numerics-strings`), and macro expansion semantics (see `07-generics-traits-macros`). This document does not prescribe the internal implementation structure of the lexer.

This document is intended for compiler front-end implementers, formatter and static-analysis tool authors, and language specification reviewers. Numbered sections (§1–§9) are normative clauses; the abstract, scope, audience guide, terminology table, blocks marked "Note (informative)", and the verification and relations sections at the end are informative. Examples within sections illustrate semantics only and add no requirements.

- **REQ-LEX-01**: The normative requirements of this document are the items carrying `REQ-`, `ERR-`, or `BENCH-` identifiers in §3–§8; examples and "Note (non-normative)" blocks add no requirements.
- **REQ-LEX-02**: This document **MUST NOT** be read as granting permissions beyond §6; where documents conflict, ownership is decided per §2.2 of the [glossary](../glossary/README.md).

## 2. Terminology

### 2.1 Normative Language and Terms

This document uses the RFC 2119-style terms defined by `AGENTS.md` R9: **MUST**, **MUST NOT**, **SHOULD**, and **MAY**. Terminology follows `docs/glossary/`; the other-language form is given at first use. Key terms:

| English | 中文 | Meaning |
|---|---|---|
| source text | 源文本 | The byte sequence input to lexical analysis, after UTF-8 decoding as a character sequence |
| token | 记号 | The smallest syntactic unit produced by lexical analysis |
| token kind | 记号种类 | Spelling-independent token classification; English and Chinese keywords share one token kind |
| maximal munch | 最长匹配 | Tokenization rule that selects the longest legal token among competing prefixes |
| NFC (Normalization Form C) | 规范化形式 C | Unicode Normalization Form C, used for identifier comparison |
| lexical error | 词法错误 | Stable-error-code diagnostic reported at the source-text layer |

> **Note (informative):** "Illegal character" in this document means a character not permitted outside the relevant legal context; its legal uses (for example `#` in raw-string delimiters) are unaffected.

### 2.2 Related Specifications

| Specification | Relation |
|---|---|
| [02 Syntax and Grammar](02-grammar.en.md) | Consumes the token stream defined here; its §8 lists built-in attributes |
| [03 Type System](03-types.en.md) | Defines type checking and value-range constraints for literals |
| [08 FFI and ABI](08-ffi.en.md) | Specifies external symbol and ABI name rules for non-ASCII identifiers |
| [11 Target Configuration and Conditional Compilation](11-conditional-compilation.en.md) | Defines floating-point target features and capability queries |
| [Bilingual Documentation Specification](../bilingual/README.md) | Specifies keyword mapping and bilingual rules for doc comments |
| [Diagnostic Code Registry](../diagnostics/codes.en.md) | Defines registration and fields of stable error codes |
| [Glossary](../glossary/README.md) | Authoritative definitions of terms used here |
| [Exit Gates](../gates/README.md) | Specifies milestone acceptance requirements for the language specification |

## 3. Interface Contract

This chapter is the interface contract. Each subsection is one numbered clause `REQ-LEX-NN`; identifiers correspond one-to-one with the Chinese version. The tables, code blocks, and rule lists inside a subsection belong to that clause.

### 3.1 Source Text (REQ-LEX-10, formerly §1)

- A source file **MUST** be valid UTF-8; invalid UTF-8 is a lexical error (`LI-LEX-0001`).
- A UTF-8 BOM (`U+FEFF`) at the start of a file **MUST** be ignored; a `U+FEFF` anywhere else is an illegal character (`LI-LEX-0002`).
- Line endings are `LF`, `CRLF`, or a lone `CR`; the compiler treats each as one newline. Newlines matter only in line comments, doc comments, and source locations.
- Source files **SHOULD** end with `LF`; the formatter always emits `LF`.
- In script mode (`script_entry`) the first line may be a shebang: it starts with `#!` and runs to the end of the line, treated as a comment as a whole. In non-script modes a leading `#!` is also a lexical error `LI-LEX-0002` (`#` is not a legal token start).
- Source text is not normalized; only identifiers are NFC-normalized before comparison (see §3).

> **Note (informative):** Shebang handling depends on whether script entry mode is enabled when the compiler is invoked, not on whether the file contains `#!`. `CRLF` and `LF` each count as one newline in source locations.

### 3.2 Whitespace and Comments (REQ-LEX-11, formerly §2)

- Whitespace: `U+0009`, `U+000A`, `U+000D`, `U+0020`. Other Unicode whitespace (e.g. no-break space) outside strings and comments is an illegal character (`LI-LEX-0002`). Whitespace only separates tokens and carries no semantics.
- Line comment: `//` to end of line.
- Block comment: `/* ... */`; nesting **MUST** be supported; an unterminated comment is `LI-LEX-0003`.
- Doc comments: `///` (outer, documents the following item) and `//!` (inner, documents the enclosing module). `////` and `//!!` are ordinary comments. Structure and bilingual rules for doc comments are in `docs/bilingual/`.
- Comments are lexically equivalent to whitespace. An unterminated string, character literal, or raw-string delimiter is `LI-LEX-0004`.

> **Note (informative):** Nested block comments are matched by counting open/close markers; `/* /* */` is still unterminated. Comments and whitespace affect only token separation and source locations, not syntax or semantics.

### 3.3 Identifiers (REQ-LEX-12, formerly §3)

```
IDENT      = XID_Start { XID_Continue | "_" } | "_" { XID_Continue | "_" }
RAW_IDENT  = "r#" ( XID_Start | "_" ) { XID_Continue | "_" }
```

- The first character of an identifier **MUST** satisfy Unicode `XID_Start` or be `_`; subsequent characters **MUST** satisfy `XID_Continue` or be `_`.
- A lone `_` is a wildcard/placeholder, not a bindable identifier.
- Identifiers **MUST** be compared after Unicode NFC normalization; source files need not already be NFC; the compiler normalizes before interning and the formatter emits NFC.
- Identifiers are case-sensitive; no case folding is performed.
- Raw identifiers `r#name` **MUST** bypass keyword recognition and may name identifiers that coincide with keywords (e.g. `r#match`, `r#若`). `r#_` is illegal.
- Package names, module names, and package aliases follow the same identifier rules; a module name used as a file name is its NFC form plus `.li`.
- Homoglyphs (distinct code point sequences that look the same or similar after NFC) trigger a lint warning (`LI-LINT-0001`), not a hard error; rules are in `docs/bilingual/`.
- Non-ASCII identifiers are legal but **MUST NOT** automatically become C ABI symbol names; external symbol rules are in `08-ffi`.

> **Note (informative):** A raw identifier bypasses only keyword recognition; it still obeys the identifier character set and NFC rules. `r#_` is not a bindable name and is therefore illegal.

### 3.4 Keywords (REQ-LEX-13, formerly §4)

Keywords are reserved identifiers. The two spellings map to **the same token kind**, carrying a keyword ID rather than a spelling; `fn` and `函` therefore produce identical ASTs. Mixing Chinese and English is legal.

| English | Chinese | Role |
|---|---|---|
| `as` | `为` | Cast; import alias |
| `async` | `异步` | Async function/block |
| `await` | `等待` | Postfix await |
| `break` | `跳出` | Break out of a loop |
| `catch` | `捕获` | Local exception handler |
| `const` | `常量` | Const item, const function, const generic parameter |
| `continue` | `继续` | Continue loop |
| `crate` | `本包` | Path root |
| `dyn` | `动态` | Trait object |
| `else` | `否则` | Conditional branch |
| `enum` | `枚举` | Enum type |
| `exception` | `异常` | Local exception type declaration |
| `extern` | `外部` | FFI block and ABI annotation |
| `false` | `假` | Boolean literal |
| `fn` | `函` | Function |
| `for` | `对` | Iteration loop; `for` in trait impls |
| `if` | `若` | Conditional |
| `impl` | `实现` | Impl block, `impl Trait` |
| `in` | `于` | Iteration loop |
| `let` | `令` | Binding |
| `loop` | `循环` | Infinite loop |
| `macro` | `宏` | Declarative macro definition |
| `match` | `匹配` | Pattern matching |
| `mod` | `模块` | Module item |
| `move` | `移动` | Closure capture mode |
| `mut` | `可变` | Mutability |
| `null` | `空` | Null raw-pointer literal |
| `pkg` | `包内` | Only inside `pub(pkg)` |
| `priv` | `私有` | Explicit private visibility |
| `pub` | `公开` | Public visibility |
| `ref` | `引用` | By-reference pattern binding |
| `return` | `返回` | Return |
| `self` | `自身` | Method receiver; current-module path |
| `Self` | `本类型` | The type being implemented/defined |
| `static` | `静态` | Static item |
| `struct` | `结构` | Struct |
| `super` | `父模块` | Parent-module path; `pub(super)` |
| `throw` | `抛出` | Throw a local exception |
| `throws` | `可抛` | Local exception clause of a function |
| `trait` | `特征` | Trait |
| `true` | `真` | Boolean literal |
| `try` | `尝试` | Local exception try block |
| `type` | `类型` | Type alias, associated type |
| `union` | `联合` | Union (FFI layout) |
| `unsafe` | `不安全` | Unsafe block/function/impl |
| `use` | `导入` | Import item |
| `where` | `其中` | Bound clause |
| `while` | `当` | Conditional loop |

Contextual keyword: `raw` / `原始` acts as a keyword **only** after `&` and when followed by `const`/`mut` (`&raw const place`, `&raw mut place`); elsewhere it is an ordinary identifier. The `static` in `'static` is part of a lifetime token.

> **Note (informative):** The keyword ID is the compiler's internal classification marker; the specification requires only that the two spellings of one keyword produce the same token kind and the same AST, without fixing the numeric ID encoding. Keywords cannot be used as ordinary identifiers; use the raw-identifier form of §3 when such a name is needed.

### 3.5 Lifetimes and Labels (REQ-LEX-14, formerly §5)

- Lifetime token: `'` followed by an identifier, or `'static`, or `'_`. Lifetime names are NFC-normalized per identifier rules; `static` and `_` are reserved lifetime names.
- Loop label: `'label:` before a loop expression; it has the same shape as a lifetime and is distinguished by position.

> **Note (informative):** Lifetimes and loop labels share the apostrophe-prefix lexical shape; the parser determines their role from position (type/bound positions versus before a loop expression).

### 3.6 Literals (REQ-LEX-15, formerly §6)

#### §6.1 Integer Literals

```
INT = "0" | [1-9][0-9_]* | "0x"[0-9a-fA-F][0-9a-fA-F_]* | "0o"[0-7][0-7_]* | "0b"[01][01_]*
```

- Underscores may appear only between digits (not leading, trailing, or adjacent to a base prefix).
- Decimal literals must not have leading zeros (`0123` is `LI-LEX-0005`); `0` itself is legal.
- Optional suffixes: `i8 i16 i32 i64 i128 isize u8 u16 u32 u64 u128 usize`; no whitespace is allowed between the digits and the suffix.
- An unsuffixed literal takes the expected integer type from inference; when unconstrained it falls back to `i32`. The literal value must be representable in the target type, otherwise `LI-TYPE-0010`; explicit truncation requires `as` or a wrapping literal method.
- A prefix `-` applied directly to an integer literal is type-checked as one signed literal (so `-9223372036854775808i64` is allowed).

> **Note (informative):** The legality of `-9223372036854775808i64` follows from checking the leading minus together with the literal as one signed literal, rather than constructing an overflowing positive literal first and negating it. `0x_1`, `1_`, and `0x` do not match the grammar above.

#### §6.2 Floating-Point Literals

- Decimal forms: `digits "." digits [exp]` or `digits exp`, where `exp = ("e"|"E") ["+"|"-"] digits`; digits are required on both sides of the decimal point (so in `1.abs()` the `1` is an integer literal, while `1.0.abs()` is a float literal). The forms `1.` and `.5` are not supported.
- Optional suffixes: `f16 f32 f64 f128`; unsuffixed defaults to `f64`. Literals are rounded to the target format per IEEE 754 round-to-nearest, ties-to-even; out-of-range literals become `±inf`, underflow yields zero or subnormals; neither is an error.
- Whether a float literal's type is supported is determined by target features (see `11-conditional-compilation`); targets without `f16`/`f128` may provide software support, but it must be explicitly enabled as a software-float feature.
- `NaN` and `inf` are not literals; use standard library constants/constructors.

> **Note (informative):** Because digits are required on both sides of the decimal point, `1.` is not accepted as a float literal; `1.abs()` is tokenized by maximal munch as an integer literal followed by a method call.

#### §6.3 Booleans, Characters, and Bytes

- `true`/`真` and `false`/`假`, of type `bool`.
- Character literal `'c'`: exactly one Unicode scalar value, of type `char`; escapes in §6.4.
- Byte character `b'c'`: exactly one ASCII character or one `\xNN` escape (00–FF), of type `u8`; non-ASCII characters are not allowed.
- A character literal must not be empty or contain more than one scalar value (`LI-LEX-0006`).

#### §6.4 String Literals

| Form | Type | Notes |
|---|---|---|
| `"..."` | `&'static str` | UTF-8 string; literal newlines allowed |
| `r"..."`, `r#"..."#` | `&'static str` | Raw string; 0–255 `#` characters, closed by the same number of `#` |
| `b"..."`, `br"..."` | `&'static [u8; N]` | Byte string (may contain `\xNN`) |
| `c"..."`, `cr"..."` | `&'static CStr` | NUL-terminated C string; content must not contain `\0`/NUL |

- Escapes: `\n \r \t \\ \' \" \0`, `\xNN` (ASCII range 0x00–0x7F only for `str`/`char`; byte strings allow 0x00–0xFF), `\u{HEX}` (1–6 hex digits, must be a valid Unicode scalar value), and a trailing `\` before a newline continues the line and strips leading whitespace (ordinary strings only).
- `str` literals **MUST** be valid UTF-8; `\xFF` and similar in `str` are `LI-LEX-0007`.
- Byte strings may contain arbitrary bytes; raw byte strings `br` do not process `\` escapes.

> **Note (informative):** Raw strings and raw byte strings do not process escape sequences; line-continuation escapes apply only to ordinary `"..."` strings. C-string literals require content without NUL so that the automatically appended terminating NUL is unambiguous.

#### §6.5 Null Pointer Literal

`null` has an inferred raw-pointer type `*const T` or `*mut T`; without context it is `LI-TYPE-0011`. Only dereferencing a null pointer (and other invalid pointer operations) needs `unsafe` and violates the contract; creating `null` is not UB by itself.

### 3.7 Punctuation and Operator Tokens (REQ-LEX-16, formerly §7)

- Delimiters: `(` `)` `[` `]` `{` `}`.
- Punctuation: `,` `;` `:` `::` `->` `=>` `.` `..` `..=` `@` `?` `$` `'`.
- Operator tokens: `+` `-` `*` `/` `%` `&` `|` `^` `!` `&&` `||` `<<` `>>` `==` `!=` `<` `<=` `>` `>=` `=` `+=` `-=` `*=` `/=` `%=` `&=` `|=` `^=` `<<=` `>>=`.
- Explicit overflow operator tokens: checked `+?` `-?` `*?`; wrapping `+%` `-%` `*%`; saturating `+|` `-|` `*|`; wrapping shifts `<<%` `>>%`. Lexing uses maximal munch; `+?` and postfix `?` are distinguished by maximal munch.
- `$` is allowed only in declarative macro definitions and transcriptions; elsewhere it is `LI-LEX-0008`. `#` appears only in raw-string delimiters; elsewhere it is `LI-LEX-0002`.
- ASCII punctuation not listed above (such as `` ` `` or `\`) outside strings/comments is `LI-LEX-0002`.

> **Note (informative):** Maximal munch is the sole tie-breaker for tokenization. For example `a +? b` is tokenized with `+?`, while the `?` in `x?` is a postfix operator; context and whitespace do not alter the maximal-munch result.

### 3.8 Attributes (REQ-LEX-17, formerly §8)

- Attribute syntax: `@` path [ `(` attribute input `)` ]. The attribute input is a lexically balanced, parenthesized token sequence parsed by the specific attribute's grammar.
- The list of built-in attributes is in 02 §8; an unknown attribute is `LI-ATTR-0001`, and invalid arguments to a built-in attribute are `LI-ATTR-0002`.
- Procedural macros **MUST NOT** define new attribute syntax; optional procedural-macro attributes must be explicitly declared and use the sandbox channel (see `07-generics-traits-macros`).

> **Note (informative):** The lexer recognizes only the attribute prefix and the balanced token sequence inside parentheses; it does not validate attribute names or argument semantics. That validation belongs to `02-grammar` and the attribute semantics specifications.

## 4. Process

This chapter describes the process for applying this specification and adds no semantic rules.

1. Decode the source file as UTF-8, skipping a leading BOM and recording line positions.
2. Remove whitespace and comments (nested block comments, doc comments) while keeping positional records.
3. Split tokens by maximal munch, recognize keywords and raw identifiers, and compare identifiers after Unicode NFC.
4. Lex literals, punctuation, operators, and attribute prefixes; emit the token stream and lexical diagnostics.

- **REQ-LEX-40**: An implementation **MUST** apply this specification in the order above; failure at any step **MUST NOT** produce a build artifact that is subject to acceptance.

## 5. Error Codes

- **ERR-LEX-01**: The error behavior listed here **MUST** be reported with the stable error code shown in §5 or registered in the [error-code registry](../diagnostics/codes.en.md); unregistered codes **MUST NOT** appear in published builds.

### 5.1 Lexical Errors (ERR-LEX-01, formerly §9)

Lexical errors are always reported at the source-text level with a stable error code (range `LI-LEX-0001`–`LI-LEX-0099`; registry in `docs/diagnostics/codes.en.md`). After the first error the compiler **MUST** continue scanning to report further lexical errors in the same file, but **MAY** stop when the error count reaches a cap (default 100).

| Error code | Trigger | Reference |
|---|---|---|
| `LI-LEX-0001` | Source file is not valid UTF-8 | §1 |
| `LI-LEX-0002` | Illegal character; leading `#!` in non-script mode; `#` in an illegal position; unlisted ASCII punctuation | §1, §2, §7 |
| `LI-LEX-0003` | Unterminated nested block comment | §2 |
| `LI-LEX-0004` | Unterminated string, character literal, or raw-string delimiter | §2 |
| `LI-LEX-0005` | Decimal integer literal with a leading zero | §6.1 |
| `LI-LEX-0006` | Character literal empty or containing more than one scalar value | §6.3 |
| `LI-LEX-0007` | `str` literal contains invalid UTF-8 (e.g. `\xFF`) | §6.4 |
| `LI-LEX-0008` | `$` outside declarative macros | §7 |

> **Note (informative):** This table summarizes the lexical error codes appearing in this document; it neither extends nor replaces the registry in `docs/diagnostics/codes.en.md`. Full fields and structured diagnostic formats follow that registry.

## 6. Permissions

This module defines no runtime capabilities and adds no permission kinds.

- **REQ-LEX-60**: No clause of this document **MUST** be read as granting file, network, process, or environment access; grant, declaration, and enforcement of permissions follow the [permission model](../permissions/README.md).

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Counting rule | Fallback |
|---|---|---|---|---|---|
| Paired clauses and headings | Clause ID sets equal across languages; heading depth sequences identical | Run the check script in §9 | All documents | Exact counts; any miss fails | Any mismatch fails the gate |
| Error-code citations | Every cited code is registered | Run the check script in §9 | All error codes | Exact counts | Any unregistered code fails the gate |
| Performance thresholds | None in this document | Given by `BENCH-*` clauses of the [benchmark specification](../benchmarks/README.md) | Per benchmark spec | Per benchmark spec | Unmeasured claims MUST NOT be reported as passing |

The 100-error cap and truncation notice are not implemented (TBD: no cap logic; unblocked when §4.2 of the diagnostics specification is implemented).

- **BENCH-LEX-01**: This document has 13 clauses and 8 contract subsections; the counts **MUST** be equal in both languages. Measured by the §9 script over all documents; fallback is failure on unequal counts.

## 8. Compatibility and Versions

- This document is frozen at M0 (`spec_version: 0.1.0`, status `frozen`); semantic changes are introduced only by a new edition, with a deprecation warning at least one edition in advance.
- Error codes and error behavior are stable before 1.0.0; adding or changing a code **MUST** update the [error-code registry](../diagnostics/codes.en.md) and stay paired across languages.
- **REQ-LEX-80**: Version changes **MUST** record evidence per the [gate specification](../gates/README.md); a target not declared in the target matrix **MUST NOT** be claimed as supported.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-LEX-01 | Automated script | Run the §9 script to compare clause IDs, acceptance-case IDs, and heading depth sequences across languages | Prints `ok=True` |
| AC-LEX-02 | Explicit test item | The same program written with English and with Chinese keywords yields identical token kinds and ASTs; raw identifiers and maximal munch each have positive and negative cases | All cases pass with no unexpected failure |
| AC-LEX-03 | Automated script | Check every error code cited in the body is registered | 0 unregistered codes |

### 9.1 Verification focus

The following are acceptance focus points (informative; they describe behavior that tests should cover):

1. Errors at the source-text layer must hit the stable error codes in the table above; when a file contains multiple lexical errors, reporting must continue until the error cap is reached.
2. Keyword bilingual equivalence must be verifiable: the same program written with English and Chinese keywords must produce the same token-kind sequence and AST.
3. NFC equivalence of identifiers, `r#` raw identifiers bypassing keywords, and maximal-munch tokenization (`+?` versus postfix `?`, `1.abs()` versus `1.0.abs()`) should each have positive and negative test cases.
4. Formatter output must satisfy the `LF` line-ending requirement and the NFC identifier form.

### 9.2 Acceptance check script

```sh
python3 - <<'PY'
import re, sys
en = open('docs/language/01-lexical.en.md', encoding='utf-8').read()
zh = open('docs/language/01-lexical.zh-CN.md', encoding='utf-8').read()
def ids(t, p):
    return sorted(set(re.findall(p + r'-\d+', t)))
def heads(t):
    d, f = [], False
    for l in t.splitlines():
        if l.startswith('```'):
            f = not f
            continue
        if not f:
            m = re.match(r'^(#{1,6})\s', l)
            if m:
                d.append(len(m.group(1)))
    return d
rc = 'REQ-LEX'
ac = 'AC-LEX'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 13
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
