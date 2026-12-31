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

## 1. Source Text

- A source file **MUST** be valid UTF-8; invalid UTF-8 is a lexical error (`LI-LEX-0001`).
- A UTF-8 BOM (`U+FEFF`) at the start of a file **MUST** be ignored; a `U+FEFF` anywhere else is an illegal character (`LI-LEX-0002`).
- Line endings are `LF`, `CRLF`, or a lone `CR`; the compiler treats each as one newline. Newlines matter only in line comments, doc comments, and source locations.
- Source files **SHOULD** end with `LF`; the formatter always emits `LF`.
- In script mode (`script_entry`) the first line may be a shebang: it starts with `#!` and runs to the end of the line, treated as a comment as a whole. In non-script modes a leading `#!` is also a lexical error `LI-LEX-0002` (`#` is not a legal token start).
- Source text is not normalized; only identifiers are NFC-normalized before comparison (see §3).

## 2. Whitespace and Comments

- Whitespace: `U+0009`, `U+000A`, `U+000D`, `U+0020`. Other Unicode whitespace (e.g. no-break space) outside strings and comments is an illegal character (`LI-LEX-0002`). Whitespace only separates tokens and carries no semantics.
- Line comment: `//` to end of line.
- Block comment: `/* ... */`; nesting **MUST** be supported; an unterminated comment is `LI-LEX-0003`.
- Doc comments: `///` (outer, documents the following item) and `//!` (inner, documents the enclosing module). `////` and `//!!` are ordinary comments. Structure and bilingual rules for doc comments are in `spec/bilingual/`.
- Comments are lexically equivalent to whitespace. An unterminated string, character literal, or raw-string delimiter is `LI-LEX-0004`.

## 3. Identifiers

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
- Homoglyphs (distinct code point sequences that look the same or similar after NFC) trigger a lint warning (`LI-LINT-0001`), not a hard error; rules are in `spec/bilingual/`.
- Non-ASCII identifiers are legal but **MUST NOT** automatically become C ABI symbol names; external symbol rules are in 08.

## 4. Keywords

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

## 5. Lifetimes and Labels

- Lifetime token: `'` followed by an identifier, or `'static`, or `'_`. Lifetime names are NFC-normalized per identifier rules; `static` and `_` are reserved lifetime names.
- Loop label: `'label:` before a loop expression; it has the same shape as a lifetime and is distinguished by position.

## 6. Literals

### 6.1 Integer Literals

```
INT = "0" | [1-9][0-9_]* | "0x"[0-9a-fA-F][0-9a-fA-F_]* | "0o"[0-7][0-7_]* | "0b"[01][01_]*
```

- Underscores may appear only between digits (not leading, trailing, or adjacent to a base prefix).
- Decimal literals must not have leading zeros (`0123` is `LI-LEX-0005`); `0` itself is legal.
- Optional suffixes: `i8 i16 i32 i64 i128 isize u8 u16 u32 u64 u128 usize`; no whitespace is allowed between the digits and the suffix.
- An unsuffixed literal takes the expected integer type from inference; when unconstrained it falls back to `i32`. The literal value must be representable in the target type, otherwise `LI-TYPE-0010`; explicit truncation requires `as` or a wrapping literal method.
- A prefix `-` applied directly to an integer literal is type-checked as one signed literal (so `-9223372036854775808i64` is allowed).

### 6.2 Floating-Point Literals

- Decimal forms: `digits "." digits [exp]` or `digits exp`, where `exp = ("e"|"E") ["+"|"-"] digits`; digits are required on both sides of the decimal point (so in `1.abs()` the `1` is an integer literal, while `1.0.abs()` is a float literal). The forms `1.` and `.5` are not supported.
- Optional suffixes: `f16 f32 f64 f128`; unsuffixed defaults to `f64`. Literals are rounded to the target format per IEEE 754 round-to-nearest, ties-to-even; out-of-range literals become `±inf`, underflow yields zero or subnormals; neither is an error.
- Whether a float literal's type is supported is determined by target features (see 11); targets without `f16`/`f128` may provide software support, but it must be explicitly enabled as a software-float feature.
- `NaN` and `inf` are not literals; use standard library constants/constructors.

### 6.3 Booleans, Characters, and Bytes

- `true`/`真` and `false`/`假`, of type `bool`.
- Character literal `'c'`: exactly one Unicode scalar value, of type `char`; escapes in §6.4.
- Byte character `b'c'`: exactly one ASCII character or one `\xNN` escape (00–FF), of type `u8`; non-ASCII characters are not allowed.
- A character literal must not be empty or contain more than one scalar value (`LI-LEX-0006`).

### 6.4 String Literals

| Form | Type | Notes |
|---|---|---|
| `"..."` | `&'static str` | UTF-8 string; literal newlines allowed |
| `r"..."`, `r#"..."#` | `&'static str` | Raw string; 0–255 `#` characters, closed by the same number of `#` |
| `b"..."`, `br"..."` | `&'static [u8; N]` | Byte string (may contain `\xNN`) |
| `c"..."`, `cr"..."` | `&'static CStr` | NUL-terminated C string; content must not contain `\0`/NUL |

- Escapes: `\n \r \t \\ \' \" \0`, `\xNN` (ASCII range 0x00–0x7F only for `str`/`char`; byte strings allow 0x00–0xFF), `\u{HEX}` (1–6 hex digits, must be a valid Unicode scalar value), and a trailing `\` before a newline continues the line and strips leading whitespace (ordinary strings only).
- `str` literals **MUST** be valid UTF-8; `\xFF` and similar in `str` are `LI-LEX-0007`.
- Byte strings may contain arbitrary bytes; raw byte strings `br` do not process `\` escapes.

### 6.5 Null Pointer Literal

`null` has an inferred raw-pointer type `*const T` or `*mut T`; without context it is `LI-TYPE-0011`. Only dereferencing a null pointer (and other invalid pointer operations) needs `unsafe` and violates the contract; creating `null` is not UB by itself.

## 7. Punctuation and Operator Tokens

- Delimiters: `(` `)` `[` `]` `{` `}`.
- Punctuation: `,` `;` `:` `::` `->` `=>` `.` `..` `..=` `@` `?` `$` `'`.
- Operator tokens: `+` `-` `*` `/` `%` `&` `|` `^` `!` `&&` `||` `<<` `>>` `==` `!=` `<` `<=` `>` `>=` `=` `+=` `-=` `*=` `/=` `%=` `&=` `|=` `^=` `<<=` `>>=`.
- Explicit overflow operator tokens: checked `+?` `-?` `*?`; wrapping `+%` `-%` `*%`; saturating `+|` `-|` `*|`; wrapping shifts `<<%` `>>%`. Lexing uses maximal munch; `+?` and postfix `?` are distinguished by maximal munch.
- `$` is allowed only in declarative macro definitions and transcriptions; elsewhere it is `LI-LEX-0008`. `#` appears only in raw-string delimiters; elsewhere it is `LI-LEX-0002`.
- ASCII punctuation not listed above (such as `` ` `` or `\`) outside strings/comments is `LI-LEX-0002`.

## 8. Attributes

- Attribute syntax: `@` path [ `(` attribute input `)` ]. The attribute input is a lexically balanced, parenthesized token sequence parsed by the specific attribute's grammar.
- The list of built-in attributes is in 02 §8; an unknown attribute is `LI-ATTR-0001`, and invalid arguments to a built-in attribute are `LI-ATTR-0002`.
- Procedural macros **MUST NOT** define new attribute syntax; optional procedural-macro attributes must be explicitly declared and use the sandbox channel (see 07).

## 9. Lexical Errors

Lexical errors are always reported at the source-text level with a stable error code (range `LI-LEX-0001`–`LI-LEX-0099`; registry in `spec/diagnostics/codes`). After the first error the compiler **MUST** continue scanning to report further lexical errors in the same file, but **MAY** stop when the error count reaches a cap (default 100).
