---
title: Syntax and Grammar
document_id: LI-SPEC-LANG-020
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# 02 Syntax and Grammar

English | [简体中文](02-grammar.zh-CN.md)

## 1. Purpose and Non-Goals

This document gives the context-free grammar (EBNF) of li, token conventions, item and member structure, statement and expression precedence, patterns, constant expressions, legal positions of built-in attributes, and the recovery constraints required of the parser. Together with `01-lexical`, it forms the syntactic front-end contract of the compiler; all Chinese and English keywords match the same token kind.

- **Scope**: grammar of files, items, generic parameters, bounds, types, blocks, statements, expressions, patterns, and shared nonterminals; attribute positions; the syntactic boundary and allowed forms of constant expressions; hard requirements for parse diagnostics and error recovery.
- **Non-goals**: tokenization and token definitions (see `01-lexical`), name resolution and type checking (see `03-types` and `10-modules-entry`), macro expansion semantics (see `07-generics-traits-macros`), and target-dependent conditional-compilation evaluation (see `11-conditional-compilation`). The grammar does not prescribe a parser algorithm.

This document is intended for compiler front-end and CST/AST implementers, formatter and static-analysis tool authors, and language specification reviewers. §1–§10 are normative clauses; the abstract, scope, audience guide, terminology table, blocks marked "Note (informative)", and the verification and relations sections at the end are informative. The EBNF code blocks themselves are normative grammar; examples outside code blocks illustrate semantics only.

- **REQ-GRAM-01**: The normative requirements of this document are the items carrying `REQ-`, `ERR-`, or `BENCH-` identifiers in §3–§8; examples and "Note (non-normative)" blocks add no requirements.
- **REQ-GRAM-02**: This document **MUST NOT** be read as granting permissions beyond §6; where documents conflict, ownership is decided per §2.2 of the [glossary](../glossary/README.md).

## 2. Terminology

### 2.1 Normative Language and Terms

This document uses the RFC 2119-style terms defined by `AGENTS.md` R9: **MUST**, **MUST NOT**, **SHOULD**, and **MAY**. Terminology follows `docs/glossary/`; the other-language form is given at first use. Key terms:

| English | 中文 | Meaning |
|---|---|---|
| item | 项 | Top-level definition in a module or file: functions, types, constants, modules, imports, etc. |
| irrefutable pattern | 不可反驳模式 | Pattern that necessarily matches every value of its type |
| place expression | 位置表达式 | Expression denoting an addressable storage location; usable on the left of an assignment |
| diverge | 发散 | Expression whose type is `!` and which yields no normal value |
| constant expression | 常量表达式 | Expression evaluable at compile time, per §7 |
| informative note | 非规范说明 | Explanation, example, or rationale that imposes no requirement |

> **Note (informative):** Keyword terminals in the EBNF are written with English spellings; Chinese spellings map to the same token kind, so the grammar applies to both spellings and their mixtures.

### 2.2 Related Specifications

| Specification | Relation |
|---|---|
| [01 Lexical Structure and Tokens](01-lexical.en.md) | Defines token kinds of terminals here, keyword mapping, and lexical errors |
| [03 Type System](03-types.en.md) | Defines type well-formedness, object safety, exhaustiveness, and type errors |
| [06 Error Handling, Panic, and Allocation Failure](06-errors.en.md) | Defines enabling conditions for `throws` and `throw`/`try`/`catch` semantics |
| [07 Generics, Traits, and Macros](07-generics-traits-macros.en.md) | Defines generics, trait implementation rules, macros, and CTFE |
| [08 FFI and ABI](08-ffi.en.md) | Defines ABI names of `extern` blocks and external symbol rules |
| [09 Numerics and Text](09-numerics-strings.en.md) | Defines explicit overflow operators and numeric semantics |
| [10 Modules and Entry Points](10-modules-entry.en.md) | Defines modules, paths, visibility, and entry semantics |
| [11 Target Configuration and Conditional Compilation](11-conditional-compilation.en.md) | Defines `@cfg` and target features |
| [Bilingual Documentation Specification](../bilingual/README.md) | Defines `@bilingual` aliases and bilingual rules |
| [Diagnostic Code Registry](../diagnostics/codes.en.md) | Defines `LI-PARSE-*`, `LI-ATTR-*`, and other error codes |
| [Glossary](../glossary/README.md) | Authoritative definitions of terms used here |
| [Exit Gates](../gates/README.md) | Specifies milestone acceptance requirements for grammar and parsing |

## 3. Interface Contract

This chapter is the interface contract. Each subsection is one numbered clause `REQ-GRAM-NN`; identifiers correspond one-to-one with the Chinese version. The tables, code blocks, and rule lists inside a subsection belong to that clause.

### 3.1 Notation (REQ-GRAM-10, formerly §1)

EBNF: `[ x ]` optional, `{ x }` zero or more, `( x | y )` grouping, `"x"` terminal (keywords match the same token kind per `01-lexical`, Chinese and English being equivalent). `IDENT` is an identifier; `STRING`/`INTEGER_LITERAL`/`FLOAT_LITERAL` etc. are literal tokens; `<...>` marks attribute-specific input. `path`, `generic_args`, `literal`, and `token_tree` are given in §9.

- Blocks use explicit `{ }` delimiters; indentation never delimits.
- Every item and every struct field **MUST** carry explicit visibility (`pub`, `pub(pkg)`, `pub(super)`, or `priv` per `01-lexical` §4); enum variants, trait members, and trait-impl members **MUST NOT** carry visibility.
- Modules, statements, expressions, and patterns have no automatic semicolon insertion.

> **Note (informative):** Explicit visibility makes public interfaces auditable; there is no default visibility other than the four forms `pub`, `pub(pkg)`, `pub(super)`, and `priv`. Line endings and indentation do not change syntax.

### 3.2 Source Files and Items (REQ-GRAM-11, formerly §2)

```
file            = { item } ;
item            = { attribute } visibility item_kind ;
visibility      = "pub" [ "(" ( "pkg" | "super" ) ")" ] | "priv" ;
item_kind       = fn_item | struct_item | enum_item | union_item | trait_item | impl_item
                | type_item | const_item | static_item | mod_item | use_item
                | macro_item | extern_block | exception_item | init_item ;
```

#### §2.1 Functions and Parameters

```
fn_item         = [ "async" ] [ "unsafe" ] [ "const" ] "fn" IDENT [ generics ]
                  "(" [ params ] ")" [ throws_clause ] [ "->" type ] [ where_clause ]
                  ( block | ";" ) ;
throws_clause   = "throws" type ;
params          = self_param { "," param } [ "," ]
                | param { "," param } [ "," ] ;
self_param      = "self" | "mut" "self" | "&" [ "mut" ] "self" ;
param           = pattern ":" type ;
```

- `fn ... ;` is allowed only in trait definitions and `extern` blocks; elsewhere a function needs a body.
- `async` and `const` **MUST NOT** be combined; an `async const fn` is illegal.
- Parameter patterns **MUST** be irrefutable (identifiers, `_`, `mut`/`ref` bindings, tuples, structs, references, and other patterns without variant alternatives); `self` is for methods only.
- The `throws` clause is allowed only in packages that enable the exceptions feature (see `06-errors`).

> **Note (informative):** `fn_item` covers both block and bodyless forms; whether `;` is allowed is determined by the contextual rules above. `trait_fn` and `extern_item` are defined in §2.3 and §2.5.

#### §2.2 Structs, Enums, Unions

```
struct_item     = "struct" IDENT [ generics ]
                  ( "{" [ struct_fields ] "}" | tuple_fields ";" | ";" ) [ where_clause ] ;
struct_fields   = struct_field { "," struct_field } [ "," ] ;
struct_field    = { attribute } visibility IDENT ":" type ;
tuple_fields    = tuple_field { "," tuple_field } [ "," ] ;
tuple_field     = { attribute } visibility type ;

enum_item       = "enum" IDENT [ generics ] "{" [ enum_variants ] "}" [ where_clause ] ;
enum_variants   = variant { "," variant } [ "," ] ;
variant         = { attribute } IDENT ( variant_fields | [ "=" expr ] ) ;
variant_fields  = "(" [ variant_field { "," variant_field } [ "," ] ] ")"
                | "{" [ variant_named_field { "," variant_named_field } [ "," ] ] "}" ;
variant_field       = { attribute } type ;
variant_named_field = { attribute } IDENT ":" type ;

union_item      = "union" IDENT [ generics ] "{" [ struct_fields ] "}" [ where_clause ] ;
```

- A variant with payload fields **MUST NOT** carry a discriminant; a payload-free variant **MAY** carry `= expr` (a compile-time integer constant expression).
- Every struct field (including tuple struct fields) **MUST** carry explicit visibility; enum variant fields carry no visibility and inherit the variant's visibility.

#### §2.3 Traits and Impls

```
trait_item      = "trait" IDENT [ generics ] [ ":" bounds ] [ where_clause ]
                  "{" { trait_member } "}" ;
trait_member    = { attribute } ( assoc_type | assoc_const | trait_fn ) ;
assoc_type      = "type" IDENT [ ":" bounds ] [ "=" type ] [ where_clause ] ";" ;
assoc_const     = "const" IDENT ":" type [ "=" expr ] ";" ;
trait_fn        = [ "unsafe" ] "fn" IDENT [ generics ] "(" [ params ] ")"
                  [ throws_clause ] [ "->" type ] [ where_clause ] ( ";" | block ) ;

impl_item       = [ "unsafe" ] "impl" [ generics ] type [ "for" type ]
                  [ where_clause ] "{" { impl_member } "}" ;
impl_member     = { attribute } visibility inherent_member
                | { attribute } trait_impl_member ;
inherent_member = assoc_type_def | assoc_const_def | impl_fn ;
trait_impl_member = assoc_type_def | assoc_const_def | impl_fn ;
assoc_type_def  = "type" IDENT "=" type ";" ;
assoc_const_def = "const" IDENT ":" type "=" expr ";" ;
impl_fn         = [ "async" ] [ "unsafe" ] "fn" IDENT [ generics ] "(" [ params ] ")"
                  [ throws_clause ] [ "->" type ] [ where_clause ] block ;
```

- `impl` without `for` is an inherent impl: members **MUST** carry visibility. With `for` it is a trait impl: members **MUST NOT** carry visibility.
- Associated types, constants, and functions in a trait definition carry no visibility; they are public with the trait.
- A trait **MUST NOT** inherit another trait's implementation; after `:` comes a bound (supertrait bound). Default method bodies **MAY** be provided.

> **Note (informative):** The grammar branches at `impl_member` between inherent and trait impls; whether visibility appears is determined jointly by that branch and the rules above, rather than relaxed after the fact by a separate visibility check.

#### §2.4 Type Aliases, Constants, Statics

```
type_item       = "type" IDENT [ generics ] "=" type [ where_clause ] ";" ;
const_item      = "const" IDENT ":" type "=" expr ";" ;
static_item     = "static" [ "mut" ] IDENT ":" type "=" expr ";" ;
```

#### §2.5 Modules, Imports, Macros, Extern Blocks, Exceptions, Initializers

```
mod_item        = "mod" IDENT ( ";" | "{" { item } "}" ) ;
use_item        = "use" use_tree ";" ;
use_tree        = path [ "as" IDENT ]
                | path "::" "*"
                | path "::" "{" [ use_tree { "," use_tree } [ "," ] ] "}" ;

macro_item      = "macro" IDENT "{" { macro_rule } "}" ;
macro_rule      = "(" token_tree ")" "=>" "{" token_tree "}" ";" ;

extern_block    = "extern" STRING "{" { { attribute } extern_item } "}" ;
extern_item     = [ "unsafe" ] "fn" IDENT "(" [ extern_params ] ")" [ "->" type ] ";"
                | "static" [ "mut" ] IDENT ":" type ";" ;
extern_params   = param { "," param } [ "," ] [ "..." ] | "..." ;

exception_item  = "exception" IDENT [ ":" bounds ] [ where_clause ] ";" ;
init_item       = "init" IDENT "(" ")" [ throws_clause | "->" type ] block ;
```

- The ABI string of an `extern` block **MUST** be a defined ABI name (see `08-ffi`).
- A module has at most one `init` item.
- `self` in a `use_tree` imports the current module itself: `use a::b::{self, c};`.

> **Note (informative):** The semicolon form of `mod_item` declares an external module file, and the brace form declares an inline module; module file naming and resolution are specified in `10-modules-entry`.

### 3.3 Generics, Bounds, and Types (REQ-GRAM-12, formerly §3)

```
generics        = "<" generic_param { "," generic_param } [ "," ] ">" ;
generic_param   = { attribute } ( lifetime_param | type_param | const_param ) ;
lifetime_param  = "'" IDENT [ ":" lifetime_bounds ] ;
type_param      = IDENT [ ":" bounds ] ;
const_param     = "const" IDENT ":" type ;
where_clause    = "where" where_pred { "," where_pred } [ "," ] ;
where_pred      = lifetime_ref ":" lifetime_bounds
                | [ "for" "<" lifetime_params ">" ] type ":" bounds ;
bounds          = bound { "+" bound } [ "+" ] ;
bound           = lifetime_ref | [ "?" ] path [ "<" generic_args ">" ] ;
lifetime_bounds = lifetime_ref { "+" lifetime_ref } [ "+" ] ;
lifetime_ref    = "'" IDENT | "'static" | "'_" ;

type            = "!" | "_" | "(" [ type_list ] ")" | "[" type ";" const_expr "]" | "[" type "]"
                | "&" [ lifetime_ref ] [ "mut" ] type
                | "*" ( "const" | "mut" ) type
                | [ "for" "<" lifetime_params ">" ] "fn" [ "extern" STRING ] "(" [ type_list ] ")"
                  [ "->" type ]
                | "dyn" bounds
                | "impl" bounds
                | "<" type "as" path ">" "::" IDENT [ generic_args ]
                | path [ "<" generic_args ">" ] ;
type_list       = type { "," type } [ "," ] ;
generic_args    = generic_arg { "," generic_arg } [ "," ] ;
generic_arg     = lifetime_ref | type | const_expr | IDENT "=" type ;
const_expr      = expr ;             -- parsed as expr, then constant-checked per §7
```

- `impl Trait` is allowed only as a function parameter type or return type; `dyn` is allowed only behind a pointer/reference or as a type argument (and the trait must be object-safe, see `03-types`).
- Constant expressions in generic arguments (array lengths, `const` parameters) are checked per §7; a bare integer in an unconstrained array-length position is inferred as `usize`.
- Relaxed `?` bounds allow only `?Sized` in 0.1.0.
- Generic parameter defaults and specialization are not supported in 0.1.0.

> **Note (informative):** When `dyn` appears behind a reference or pointer it is part of the type at that position; as a type argument it is governed by the object-safety rules of `03-types`. `const_expr` is parsed as an expression first and then undergoes the constant checks of §7 in the semantic phase.

### 3.4 Statements and Blocks (REQ-GRAM-13, formerly §4)

```
block           = "{" { statement } [ expr ] "}" ;
statement       = { attribute } ( item | let_stmt | expr_stmt ) ;
let_stmt        = "let" [ "mut" ] pattern [ ":" type ] [ "=" expr ] [ "else" block ] ";" ;
expr_stmt       = expr [ ";" ] ;
```

- In a block, every expression statement except the final expression **MUST** end with `;`; however block-like expressions (`block`, `if`, `match`, `loop`, `while`, `for`, `unsafe` block, `async` block, `try` expression) used as statements may omit `;` (their value is discarded and their type must be `()` or `!`).
- The value of a block is its final expression without `;`, or `()` if none.
- The `else` block of `let ... else` **MUST** diverge (type `!`); the `let` pattern must be irrefutable.
- An empty statement `;` is illegal (`LI-PARSE-0002`).

> **Note (informative):** Because there is no automatic semicolon insertion, omitting the semicolon after a block-like expression is allowed syntactically; the expression's type must still be `()` or `!`, otherwise it is diagnosed.

### 3.5 Expressions and Precedence (REQ-GRAM-14, formerly §5)

Precedence from lowest to highest (lower level binds looser):

| Level | Expressions | Associativity |
|---|---|---|
| 1 | Closures `[move] \|...\| expr`, `return`, `break`, `continue`, `throw`, `..`/`..=` ranges | see below |
| 2 | `=` `+=` `-=` `*=` `/=` `%=` `&=` `|=` `^=` `<<=` `>>=` | right |
| 3 | `\|\|` | left |
| 4 | `&&` | left |
| 5 | `==` `!=` `<` `<=` `>` `>=` | non-associative |
| 6 | `\|` (bitwise OR) | left |
| 7 | `^` | left |
| 8 | `&` | left |
| 9 | `<<` `>>` `<<%` `>>%` | left |
| 10 | `+` `-` `+?` `-?` `+%` `-%` `+\|` `-\|` | left |
| 11 | `*` `/` `%` `*?` `*%` `*\|` | left |
| 12 | `as` | left |
| 13 | Prefix `-` `!` `*` `&` `&mut` `&raw const` `&raw mut` | prefix |
| 14 | Postfix `.field` `.0` `.method(...)` `(...)` `[...]` `?` `.await` | left |
| 15 | Primary expressions | — |

```
expr            = closure_expr | jump_expr | range_expr | assign_expr ;
closure_expr    = [ "move" ] "|" [ closure_params ] "|" [ "->" type ] expr
                | [ "move" ] "||" [ "->" type ] expr ;
closure_params  = pattern [ ":" type ] { "," pattern [ ":" type ] } [ "," ] ;
jump_expr       = "return" [ expr ] | "throw" expr
                | "break" [ lifetime_ref ] [ expr ] | "continue" [ lifetime_ref ] ;
range_expr      = binary_expr [ ( ".." | "..=" ) binary_expr ] ;
assign_expr     = binary_expr { assign_op binary_expr } ;
assign_op       = "=" | "+=" | "-=" | "*=" | "/=" | "%=" | "&=" | "|=" | "^=" | "<<=" | ">>=" ;

binary_expr     = unary_expr { binary_op unary_expr } ;   (parsed per the precedence table above)
unary_expr      = unary_op unary_expr | cast_expr ;
unary_op        = "-" | "!" | "*" | "&" | "&" "mut" | "&" "raw" "const" | "&" "raw" "mut" ;
cast_expr       = postfix_expr { "as" type } ;
postfix_expr    = primary_expr { postfix_op } ;
postfix_op      = "." IDENT [ "::" generic_args ] [ "(" [ expr_list ] ")" ]
                | "." INTEGER_LITERAL
                | "(" [ expr_list ] ")"
                | "[" expr "]"
                | "?" | "." "await" ;

primary_expr    = literal | "null" | "self" | path_expr [ "!" macro_delim ] | struct_literal
                | "(" [ expr_list ] ")" | "[" [ array_items ] "]"
                | block | if_expr | match_expr | loop_expr | while_expr | for_expr
                | "unsafe" block | "async" [ "move" ] block | try_expr
                | jump_expr | closure_expr | range_expr ;
path_expr       = path [ "::" generic_args ] ;
macro_delim     = "(" token_tree ")" | "[" token_tree "]" | "{" token_tree "}" ;
struct_literal  = path "{" [ struct_expr_fields ] "}" ;
struct_expr_fields = struct_expr_field { "," struct_expr_field } [ "," ] ;
struct_expr_field  = IDENT [ ":" expr ] | ".." expr ;
expr_list       = expr { "," expr } [ "," ] ;
array_items     = expr { "," expr } [ "," ] | expr ";" expr ;

if_expr         = "if" condition block [ "else" ( if_expr | block ) ] ;
condition       = expr_no_struct | "let" pattern "=" expr_no_struct ;
match_expr      = "match" expr_no_struct "{" { match_arm } "}" ;
match_arm       = { attribute } pattern [ "if" expr ] "=>" expr [ "," ] ;
loop_expr       = "loop" block ;
while_expr      = "while" condition block ;
for_expr        = "for" pattern "in" expr block ;
try_expr        = "try" block { "catch" pattern [ ":" type ] block } ;
```

- `expr_no_struct` is the same grammar as `expr` but does not parse a struct literal at the top level: in `if`/`while` conditions and the scrutinee of `match`, `Point { x: 1 }` must be written `(Point { x: 1 })`.
- Closures **MUST** always write `|...|` (zero parameters: `||`); a single-parameter closure with no type annotation may not omit the delimiters either.
- Checked operators `a +? b` etc. yield `Option<T>`; wrapping operators `a +% b` etc. and saturating operators `a +| b` etc. yield `T` (see `09-numerics-strings`).
- The left side of an assignment must be a place expression (variable, field, index, dereference); the left side of a compound assignment is evaluated once.
- A `try` expression **MUST** have at least one `catch` clause; clauses are tried in written order; the last clause may be a catch-all without type annotation.
- Range expressions are allowed only as the iterable of `for`, as slice indices, or in contexts expecting a range type; float ranges are allowed.
- In `break 'label expr`, `'label` must name an enclosing loop label; `break` with a value is allowed only for `loop`.
- In struct-literal update syntax `..base`, remaining fields are moved/copied from `base`; fields given explicitly are not taken from `base`.

> **Note (informative):** The entry alternatives of `expr` are selected by precedence and context; `range_expr`, `closure_expr`, and `jump_expr` also appear in `primary_expr` so they can be used as subexpressions or call arguments. The closure delimiters are always present, avoiding ambiguity with the `||` logical OR.

### 3.6 Patterns (REQ-GRAM-15, formerly §6)

```
pattern          = [ "|" ] pattern_no_or { "|" pattern_no_or } ;
pattern_no_or    = "_" | ".." | literal [ ".." [ "=" ] literal ]
                 | "(" [ pattern_items ] ")"
                 | "[" [ pattern_items ] "]"
                 | "&" [ "mut" ] pattern_no_or
                 | "ref" [ "mut" ] IDENT [ "@" pattern_no_or ]
                 | "mut" IDENT [ "@" pattern_no_or ]
                 | IDENT [ "@" pattern_no_or ]
                 | path [ "(" [ pattern_items ] ")" | "{" [ field_patterns ] "}" ] [ "@" pattern_no_or ] ;
pattern_items    = pattern_item { "," pattern_item } [ "," ] ;
pattern_item     = ".." | pattern_no_or ;
field_patterns   = field_pattern { "," field_pattern } [ "," ] ;
field_pattern    = IDENT [ ":" pattern_no_or ] | ".." ;
literal          = [ "-" ] ( INTEGER_LITERAL | FLOAT_LITERAL ) | CHAR_LITERAL | BYTE_LITERAL
                 | STRING_LITERAL | BYTE_STRING_LITERAL | "true" | "false" ;
```

- Pattern matching must be exhaustive (see `03-types`); `_` introduces no name; `..` matches the remaining elements in tuple/slice/struct patterns, at most once.
- The type of a literal pattern is inferred from the matched value; `a..b` is half-open, `a..=b` is closed.
- `@` binds a whole subpattern to a name; `ref`/`ref mut` bind by reference.

> **Note (informative):** The `literal` nonterminal in §6 lists the literal forms permitted in patterns, which differ from those in the expression `literal` nonterminal of §9 (patterns do not use C-string or raw-string forms). Pattern exhaustiveness and reachability checking belong to `03-types` §11.

### 3.7 Constant Expressions (REQ-GRAM-16, formerly §7)

Constant expressions are used for array lengths, constant generic arguments, enum discriminants, associated constants, and `const` initializers. **Allowed** forms: literals, paths to constants/associated constants, blocks (only `let` bindings, pure operations, calls to `const fn`, constant control flow), operations and casts, tuple/array/struct construction, `if`/`match`, `loop`. **Forbidden**: IO, FFI calls, `unsafe` operations, access to mutable statics, bit-reinterpreting floats, and operations depending on runtime addresses. Exceeding CTFE resource limits is a compile error (`LI-CTFE-*`, see `07-generics-traits-macros`).

> **Note (informative):** Constant evaluation happens at compile time via the compiler's internal evaluator; it generates no target code that runs on the target. Diagnostics for constant checks and evaluation resource limits follow `07-generics-traits-macros` and `docs/diagnostics/codes.en.md`.

### 3.8 Built-in Attributes (REQ-GRAM-17, formerly §8)

Attributes **MUST** appear only in the positions below; a legal attribute in any other position is `LI-ATTR-0003`.

| Attribute | Allowed on | Meaning |
|---|---|---|
| `@test`, `@bench`, `@snapshot` | Free functions (no parameters, returns `()`) | Test/benchmark/snapshot entry; not compiled into production binaries by default |
| `@cfg(pred)` | Items, statements, match arms | Structured conditional compilation (see `11-conditional-compilation`) |
| `@cfg_attr(pred, attr)` | Items, statements, match arms | Equivalent to writing `attr` when the predicate is true |
| `@repr(...)` | Structs, enums, unions | Layout: `C`, `li-stable`, `packed`, `packed(N)`, `transparent`, integer discriminant |
| `@derive(Trait, ...)` | Structs, enums, unions | Compiler built-in derives (not proc macros): `Copy`, `Clone`, `Debug`, `Eq`, `Serialize`, `Deserialize`, etc. |
| `@bilingual("alias")` | Items, inherent impl members, trait members | Declares an alias spelling in the other language for a public API; the alias resolves to the same item and does not enter ABI/symbol names |
| `@inline` | Functions | Inlining hint |
| `@instantiate(T1, T2, ...)` | Generic functions, generic impls | Force generation of the listed concrete instantiations in the defining package (precompilation and code-size control) |
| `@export(abi="...", name="...")` | Free functions | Export external entry: ABI name and stable ASCII symbol name |
| `@link_name("...")` | `extern` functions/statics | External ASCII symbol name |
| `@link(kind="static"\|"dynamic", name="...")` | `extern` blocks | Library link declaration |
| `@entry(kind)` | Free functions in the root module | Entry: `main`, `bare`, `task`, `script` (see `10-modules-entry`; no bytecode/VM target) |
| `@abort_on_unwind` | `extern` exported functions | Explicitly abort at the boundary instead of unwinding (see `06-errors`, `08-ffi`) |
| `@fast_math` | Functions | Explicitly relax IEEE 754 (see `09-numerics-strings`) |
| `@reflect` | Type definitions | Generate runtime type information on demand (see `09-numerics-strings`) |
| `@proc_macro` | Free functions in procedural-macro packages | Marks procedural-macro entry points (see `07-generics-traits-macros`) |
| `@allow(lint)`, `@warn(lint)`, `@deny(lint)` | Items, statements | Adjust lint level |
| `@deprecated(note="...")` | Items | Emit a deprecation diagnostic at use sites |

- Attribute arguments are parsed per each attribute's grammar; an unknown attribute is `LI-ATTR-0001` and invalid arguments are `LI-ATTR-0002`.
- Attributes **MUST NOT** change the grammar or introduce new keywords; except for `@cfg` and `@bilingual`, attributes do not affect name resolution. `@bilingual` only registers an alias in the same namespace without changing item identity, layout, or symbol names; rules are in `docs/bilingual/`.

> **Note (informative):** Wrong attribute position, unknown attributes, and invalid arguments use distinct stable error codes; `@cfg` deletion semantics are specified in `11-conditional-compilation`, and non-matching nodes must still parse.

### 3.9 Shared Nonterminals (REQ-GRAM-18, formerly §9)

```
path            = [ "::" ] path_segment { "::" path_segment } ;
path_segment    = IDENT | "super" | "self" | "crate" | "Self" ;
literal         = INTEGER_LITERAL | FLOAT_LITERAL | CHAR_LITERAL | BYTE_LITERAL
                | STRING_LITERAL | BYTE_STRING_LITERAL | C_STRING_LITERAL
                | RAW_STRING_LITERAL | RAW_BYTE_STRING_LITERAL | RAW_C_STRING_LITERAL
                | "true" | "false" ;
token_tree      = any balanced token sequence (parentheses/brackets/braces must match), used in
                  macro rules and invocations; inside it `$` metavariables and repetitions
                  `$( ... ) sep *`, `$( ... ) sep +`, `$( ... ) sep ?` are allowed.
```

## 4. Process

This chapter describes the process for applying this specification and adds no semantic rules.

1. Consume the token stream and build the AST from item productions.
2. Parse executable structure by the statement and block grammar.
3. Parse expressions by precedence and associativity (table in §5).
4. Parse patterns, constant expressions, and attributes; report syntax errors and recover.

- **REQ-GRAM-40**: An implementation **MUST** apply this specification in the order above; failure at any step **MUST NOT** produce a build artifact that is subject to acceptance.

## 5. Error Codes

- **ERR-GRAM-01**: The error behavior listed here **MUST** be reported with the stable error code shown in §5 or registered in the [error-code registry](../diagnostics/codes.en.md); unregistered codes **MUST NOT** appear in published builds.

### 5.1 Parse Errors (ERR-GRAM-01, formerly §10)

Parse errors use stable error codes (`LI-PARSE-*`, `LI-ATTR-*`). Error recovery **MUST** guarantee: a single error never causes an infinite loop; the reported location **MUST** point at the first token where parsing cannot continue; follow-on errors after recovery **MUST NOT** contradict the first error. The parser **MUST** stop at `--error-limit` (default 100).

> **Note (informative):** The error-recovery strategy (synchronization points, discarded token spans, etc.) may be chosen by the implementation as long as the three hard guarantees above and the error cap hold. Diagnostic format and error-code registration are in `docs/diagnostics/`.

## 6. Permissions

This module defines no runtime capabilities and adds no permission kinds.

- **REQ-GRAM-60**: No clause of this document **MUST** be read as granting file, network, process, or environment access; grant, declaration, and enforcement of permissions follow the [permission model](../permissions/README.md).

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Counting rule | Fallback |
|---|---|---|---|---|---|
| Paired clauses and headings | Clause ID sets equal across languages; heading depth sequences identical | Run the check script in §9 | All documents | Exact counts; any miss fails | Any mismatch fails the gate |
| Error-code citations | Every cited code is registered | Run the check script in §9 | All error codes | Exact counts | Any unregistered code fails the gate |
| Performance thresholds | None in this document | Given by `BENCH-*` clauses of the [benchmark specification](../benchmarks/README.md) | Per benchmark spec | Per benchmark spec | Unmeasured claims MUST NOT be reported as passing |

- **BENCH-GRAM-01**: This document has 14 clauses and 9 contract subsections; the counts **MUST** be equal in both languages. Measured by the §9 script over all documents; fallback is failure on unequal counts.

## 8. Compatibility and Versions

- This document is frozen at M0 (`spec_version: 0.1.0`, status `frozen`); semantic changes are introduced only by a new edition, with a deprecation warning at least one edition in advance.
- Error codes and error behavior are stable before 1.0.0; adding or changing a code **MUST** update the [error-code registry](../diagnostics/codes.en.md) and stay paired across languages.
- **REQ-GRAM-80**: Version changes **MUST** record evidence per the [gate specification](../gates/README.md); a target not declared in the target matrix **MUST NOT** be claimed as supported.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-GRAM-01 | Automated script | Run the §9 script to compare clause IDs, acceptance-case IDs, and heading depth sequences across languages | Prints `ok=True` |
| AC-GRAM-02 | Explicit test item | Every public nonterminal listed in §9 has at least one accepting and one rejecting case | All cases pass with no unexpected failure |
| AC-GRAM-03 | Automated script | Check every error code cited in the body is registered | 0 unregistered codes |

### 9.1 Verification focus

The following are acceptance focus points (informative):

1. The grammar must accept all constructs conforming to §2–§9 and reject violations such as: an item or struct field without visibility, an empty statement `;`, an illegal `async const fn`, an inherent `impl` member omitting visibility, and parent-level visibility forms other than `pub(pkg)`/`pub(super)`.
2. Precedence and associativity must have positive and negative test coverage, including explicit overflow operators (`+?`, etc.) and the adjacent `as` level.
3. `expr_no_struct` must exhibit the expected parsing restriction in `if`/`while` conditions and the scrutinee of `match`.
4. Parser error recovery must be testable: no infinite loop on a single error, location at the first token where parsing cannot continue, follow-on diagnostics not contradicting the first error, and stopping at `--error-limit`.
5. Attribute position and attribute-name/argument validation should hit `LI-ATTR-0001`, `LI-ATTR-0002`, and `LI-ATTR-0003` respectively.

### 9.2 Acceptance check script

```sh
python3 - <<'PY'
import re, sys
en = open('docs/language/02-grammar.en.md', encoding='utf-8').read()
zh = open('docs/language/02-grammar.zh-CN.md', encoding='utf-8').read()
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
rc = 'REQ-GRAM'
ac = 'AC-GRAM'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 14
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
