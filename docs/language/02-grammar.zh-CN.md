---
title: 语法与文法
document_id: LI-SPEC-LANG-020
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: zh-CN
---

# 02 语法与文法

简体中文 | [English](02-grammar.en.md)

## 1. 目的与非目标

本文给出 li 的上下文无关文法（EBNF）、记号约定、项与成员结构、语句与表达式优先级、模式、常量表达式、内建属性的合法位置，以及解析错误恢复必须满足的约束。本文与 `01-lexical` 共同构成编译器的语法前端契约；所有中英关键字按同一记号种类匹配。

- **范围**：文件、项、泛型参数、约束、类型、块、语句、表达式、模式、公共非终结符的语法；属性位置；常量表达式的语法边界与允许形式；解析诊断与错误恢复的硬性要求。
- **非目标**：词法切分与记号定义（见 `01-lexical`）、名字解析与类型检查（见 `03-types` 与 `10-modules-entry`）、宏展开语义（见 `07-generics-traits-macros`）、目标相关的条件编译求值（见 `11-conditional-compilation`）。文法不规定解析器算法。

本文面向编译器前端与 CST/AST 实现者、格式化器与静态分析工具作者、语言规范评审者。§1–§10 为规范条款；摘要、范围、读者指南、术语表、标注为“说明（非规范）”的块及末尾验证与关系说明均为非规范内容。kbd 风格的 EBNF 代码块本身是规范文法；代码块之外的示例仅说明语义。

- **REQ-GRAM-01**：本文的规范性要求是 §3–§8 中带 `REQ-`、`ERR-`、`BENCH-` 编号的条目；示例与“说明（非规范）”不构成额外要求。
- **REQ-GRAM-02**：本文不得被解释为授予超出 §6 所列的权限；与其他规范冲突时按[术语表](../glossary/README.zh-CN.md) §2.2 的归属划分处理。

## 2. 术语引用

### 2.1 规范用语与术语

本文使用 `AGENTS.md` R9 的 RFC 2119 风格用语：**必须 / MUST**、**不得 / MUST NOT**、**应该 / SHOULD**、**可以 / MAY**。术语以 `docs/glossary/` 为准；首次出现给出另一语言。本文关键术语：

| 中文 | English | 含义 |
|---|---|---|
| 项 | item | 模块或文件顶层的定义，包括函数、类型、常量、模块、导入等 |
| 不可反驳模式 | irrefutable pattern | 对其类型的所有值都必然匹配成功的模式 |
| 位置表达式 | place expression | 表示可寻址存储位置的表达式，可作为赋值左侧 |
| 发散 | diverge | 表达式的类型为 `!`，不产生正常值 |
| 常量表达式 | constant expression | 可在编译期求值的表达式，规则见 §7 |
| 非规范说明 | informative note | 不构成规范要求的解释、示例或理由 |

> **说明（非规范）**：EBNF 中的关键字终结符以英文拼写书写；中文拼写映射到同一记号种类，因此本文文法同时适用于两种拼写及其混写。

### 2.2 相关规范

| 规范 | 关系 |
|---|---|
| [01 词法与记号](01-lexical.zh-CN.md) | 定义本文终端的记号种类、关键字映射与词法错误 |
| [03 类型系统](03-types.zh-CN.md) | 定义类型良构、对象安全、穷尽性与类型错误 |
| [06 错误处理、panic 与分配失败](06-errors.zh-CN.md) | 定义 `throws` 子句启用条件、`throw`/`try`/`catch` 语义 |
| [07 泛型、trait 与宏](07-generics-traits-macros.zh-CN.md) | 定义泛型、trait 实现规则、宏与 CTFE |
| [08 FFI 与 ABI](08-ffi.zh-CN.md) | 定义 `extern` 块的 ABI 名称与外部符号规则 |
| [09 数值与文本](09-numerics-strings.zh-CN.md) | 定义显式溢出运算与数值语义 |
| [10 模块与入口](10-modules-entry.zh-CN.md) | 定义模块、路径、可见性与入口语义 |
| [11 目标配置与条件编译](11-conditional-compilation.zh-CN.md) | 定义 `@cfg` 与目标特性 |
| [双语文档规范](../bilingual/README.zh-CN.md) | 定义 `@bilingual` 别名与双语规则 |
| [诊断码注册表](../diagnostics/codes.zh-CN.md) | 定义 `LI-PARSE-*`、`LI-ATTR-*` 等错误码 |
| [术语表](../glossary/README.zh-CN.md) | 本文术语的权威定义 |
| [出口门禁](../gates/README.zh-CN.md) | 规定各里程碑对文法与解析的验收要求 |

## 3. 接口契约

本章是本文的接口契约。每个小节对应一条编号条款 `REQ-GRAM-NN`，条款编号与英文版逐一对应；小节内的表格、代码块与规则列表同属该条款。

### 3.1 记号约定（REQ-GRAM-10，原 §1）

EBNF：`[ x ]` 可选，`{ x }` 零次或多次，`( x | y )` 分组，`"x"` 终结符（关键字按 `01-lexical` 的同一记号种类匹配，中英等价）。`IDENT` 为标识符，`STRING`/`INTEGER_LITERAL`/`FLOAT_LITERAL` 等为字面量记号，`<...>` 为属性相关输入。`path`、`generic_args`、`literal`、`token_tree` 在 §9 给出。

- 块使用显式定界符 `{ }`；不使用缩进定界。
- 每个项、结构体字段**必须**有显式可见性（`01-lexical` §4 的关键字 `pub`、`pub(pkg)`、`pub(super)` 或 `priv`）；枚举变体、trait 成员、trait 实现成员**不得**写可见性。
- 模块、语句、表达式、模式均无隐式分号插入。

> **说明（非规范）**：显式可见性使公开接口可审计；除 `pub`、`pub(pkg)`、`pub(super)` 与 `priv` 外不存在默认可见性。行尾与缩进不改变语法。

### 3.2 源文件与项（REQ-GRAM-11，原 §2）

```
file            = { item } ;
item            = { attribute } visibility item_kind ;
visibility      = "pub" [ "(" ( "pkg" | "super" ) ")" ] | "priv" ;
item_kind       = fn_item | struct_item | enum_item | union_item | trait_item | impl_item
                | type_item | const_item | static_item | mod_item | use_item
                | macro_item | extern_block | exception_item | init_item ;
```

#### §2.1 函数与参数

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

- `fn ... ;` 只允许出现在 trait 定义与 `extern` 块中；其他位置函数必须有块。
- `async` 与 `const` **不得**同时出现；`const fn` 中的 `async` 非法。
- 参数模式**必须**是无可反驳模式（标识符、`_`、`mut`/`ref` 绑定、元组/结构体/引用等无变体分支的模式）；`self` 仅限方法。
- `throws` 子句只允许在启用异常特性的包中书写（见 `06-errors`）。

> **说明（非规范）**：文法中 `fn_item` 同时覆盖带块与不带块的函数形式，是否允许 `;` 由上述上下文规则决定；`trait_fn` 与 `extern_item` 的定义见 §2.3 与 §2.5。

#### §2.2 结构体、枚举、联合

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

- 枚举变体若带字段载荷，**不得**写判别值；无字段载荷的变体**可以**写 `= expr`（编译期整型常量表达式）。
- 结构体（含元组结构体）的每个字段**必须**写可见性；枚举变体的字段不写可见性，继承变体的可见性。

#### §2.3 trait 与 impl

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

- `impl` 无 `for` 为固有实现：成员**必须**写可见性；有 `for` 为 trait 实现：成员**不得**写可见性。
- trait 定义中的关联类型/常量/函数成员不写可见性，语义上随 trait 公开。
- trait **不得**继承另一个 trait 的实现；`:` 后是约束（supertrait bound）。默认方法体**可以**提供。

> **说明（非规范）**：固有实现与 trait 实现的文法在 `impl_member` 层分支；可见性出现与否由该分支与上述规则共同判定，而非由单独的可见性检查事后放宽。

#### §2.4 类型别名、常量、静态项

```
type_item       = "type" IDENT [ generics ] "=" type [ where_clause ] ";" ;
const_item      = "const" IDENT ":" type "=" expr ";" ;
static_item     = "static" [ "mut" ] IDENT ":" type "=" expr ";" ;
```

#### §2.5 模块、导入、宏、外部块、异常、初始化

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

- `extern` 块的 ABI 字符串**必须**是已定义 ABI 名（见 `08-ffi`）。
- 一个模块至多一个 `init` 项。
- `use_tree` 的 `self` 关键字用于导入当前模块本身：`use a::b::{self, c};`。

> **说明（非规范）**：`mod_item` 的分号形式声明外部模块文件，花括号形式声明内联模块；模块文件命名与解析规则见 `10-modules-entry`。

### 3.3 泛型、约束与类型（REQ-GRAM-12，原 §3）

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
const_expr      = expr ;             -- 按 expr 解析，再做 §7 常量性检查
```

- `impl Trait` 只允许作为函数参数类型或返回类型；`dyn` 只允许出现在指针/引用之后或作为类型实参（必须可对象化，见 `03-types`）。
- 泛型实参位置的常量表达式（数组长度、`const` 参数）按 §7 检查；裸整数在无约束的数组长度位置推断为 `usize`。
- `?` 放宽约束在 0.1.0 只允许 `?Sized`。
- 泛型参数默认值、特化（specialization）在 0.1.0 不支持。

> **说明（非规范）**：`dyn` 出现在引用或指针之后时是该位置类型的一部分；作为类型实参时受 `03-types` 的对象安全规则约束。`const_expr` 先按表达式解析，再在语义阶段应用 §7 的常量性检查。

### 3.4 语句与块（REQ-GRAM-13，原 §4）

```
block           = "{" { statement } [ expr ] "}" ;
statement       = { attribute } ( item | let_stmt | expr_stmt ) ;
let_stmt        = "let" [ "mut" ] pattern [ ":" type ] [ "=" expr ] [ "else" block ] ";" ;
expr_stmt       = expr [ ";" ] ;
```

- 块内除最后一个表达式外，每个表达式语句**必须**以 `;` 结束；但块状表达式（`block`、`if`、`match`、`loop`、`while`、`for`、`unsafe` 块、`async` 块、`try` 表达式）作为语句时可省略 `;`（其值被丢弃，类型必须为 `()` 或 `!`）。
- 块的值是其末尾不带 `;` 的表达式；没有则为 `()`。
- `let ... else` 的 `else` 块**必须**发散（类型 `!`）；`let` 模式必须是无可反驳模式。
- 空语句 `;` 非法（`LI-PARSE-0002`）。

> **说明（非规范）**：由于不存在隐式分号插入，去掉块状表达式后的分号是语法层允许的做法；但该表达式的类型仍必须是 `()` 或 `!`，否则诊断。

### 3.5 表达式与优先级（REQ-GRAM-14，原 §5）

优先级从低到高（数字越小结合越松）：

| 级 | 表达式 | 结合性 |
|---|---|---|
| 1 | 闭包 `[move] \|...\| expr`、`return`、`break`、`continue`、`throw`、`..`/`..=` 区间 | 见下 |
| 2 | `=` `+=` `-=` `*=` `/=` `%=` `&=` `|=` `^=` `<<=` `>>=` | 右结合 |
| 3 | `\|\|` | 左结合 |
| 4 | `&&` | 左结合 |
| 5 | `==` `!=` `<` `<=` `>` `>=` | 非结合 |
| 6 | `\|`（按位或） | 左结合 |
| 7 | `^` | 左结合 |
| 8 | `&` | 左结合 |
| 9 | `<<` `>>` `<<%` `>>%` | 左结合 |
| 10 | `+` `-` `+?` `-?` `+%` `-%` `+\|` `-\|` | 左结合 |
| 11 | `*` `/` `%` `*?` `*%` `*\|` | 左结合 |
| 12 | `as` | 左结合 |
| 13 | 前缀 `-` `!` `*` `&` `&mut` `&raw const` `&raw mut` | 前缀 |
| 14 | 后缀 `.字段` `.0` `.方法(...)` `(...)` `[...]` `?` `.await` | 左结合 |
| 15 | 基本表达式 | — |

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

binary_expr     = unary_expr { binary_op unary_expr } ;   （按上表优先级与结合性解析）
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

- `expr_no_struct` 是与 `expr` 相同的文法但顶层不解析结构体字面量：在 `if`/`while` 条件与 `match` 被匹配表达式处，`Point { x: 1 }` 必须写成 `(Point { x: 1 })`。
- 闭包始终**必须**写 `|...|`（零参数为 `||`）；单参数且无类型标注也不得省略定界符。
- `a +? b` 等检查运算的结果类型是 `Option<T>`；`a +% b` 等包装、`a +| b` 等饱和结果为 `T`（见 `09-numerics-strings`）。
- 赋值的左侧必须是位置表达式（变量、字段、索引、解引用）；复合赋值左侧只求值一次。
- `try` 表达式**必须**至少有一个 `catch` 子句；`catch` 子句按书写顺序尝试；最后可以有无类型标注的兜底 `catch`。
- 区间表达式只允许作为 `for` 的迭代对象、切片索引或显式期望区间类型的上下文；浮点区间允许。
- `break 'label expr` 中 `'label` 必须指向外层循环标签；带值 `break` 只允许用于 `loop`。
- 结构体字面量更新语法 `..base` 中，剩余字段从 `base` 移动/复制；`base` 中已显式给出的字段不再从 `base` 取值。

> **说明（非规范）**：`expr` 的入口选择按优先级与上下文决定；`range_expr`、`closure_expr`、`jump_expr` 也可在 `primary_expr` 中出现，以允许其作为子表达式或调用实参。闭包定界符始终存在，避免与 `||` 逻辑或产生歧义。

### 3.6 模式（REQ-GRAM-15，原 §6）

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

- 模式匹配必须穷尽（见 `03-types`）；`_` 绑定不引入名字；`..` 在元组/切片/结构体模式中匹配剩余部分，至多一次。
- 字面量模式的类型由被匹配值推断；范围模式 `a..b` 为半开区间，`a..=b` 为闭区间。
- `@` 绑定把整个子模式绑定到名字；`ref`/`ref mut` 以引用方式绑定。

> **说明（非规范）**：§6 的 `literal` 非终结符列出模式允许的字面量形式，与 §9 中表达式用的 `literal` 非终结符所列形式不同（模式不使用 C 字符串与原始字符串形式）。模式的穷尽性与可达性检查属于 `03-types` §11。

### 3.7 常量表达式（REQ-GRAM-16，原 §7）

常量表达式用于数组长度、常量泛型实参、枚举判别值、关联常量与 `const` 项初始化。**允许**的形式：字面量、路径引用常量/关联常量、块（仅含 `let` 绑定、纯运算、调用 `const fn`、常量控制流）、运算与转换、元组/数组/结构体构造、`if`/`match`、`loop`。**禁止**：IO、FFI 调用、`unsafe` 操作、访问可变静态项、浮点位模式重解释、依赖运行时地址的运算。在 CTFE 中超出资源上限是编译错误（`LI-CTFE-*`，见 `07-generics-traits-macros`）。

> **说明（非规范）**：常量求值发生在编译期，由编译器内部求值器完成；它不生成可在目标上运行的目标代码。常量性检查与求值资源上限的诊断分别遵循 `07-generics-traits-macros` 与 `docs/diagnostics/codes.zh-CN.md`。

### 3.8 内建属性（REQ-GRAM-17，原 §8）

属性**必须**出现在下列允许位置；其他位置出现合法属性是 `LI-ATTR-0003`。

| 属性 | 允许位置 | 语义 |
|---|---|---|
| `@test`、`@bench`、`@snapshot` | 自由函数（无参数、返回 `()`） | 测试/基准/快照入口；默认不编入生产二进制 |
| `@cfg(pred)` | 项、语句、匹配臂 | 结构化条件编译（见 `11-conditional-compilation`） |
| `@cfg_attr(pred, attr)` | 项、语句、匹配臂 | 谓词为真时等价于写 `attr` |
| `@repr(...)` | 结构体、枚举、联合 | 布局：`C`、`li-stable`、`packed`、`packed(N)`、`transparent`、整型判别式 |
| `@derive(Trait, ...)` | 结构体、枚举、联合 | 编译器内建派生（非过程宏），如 `Copy`、`Clone`、`Debug`、`Eq`、`Serialize`、`Deserialize` |
| `@bilingual("alias")` | 项、固有实现成员、trait 成员 | 为公开 API 声明另一语言拼写的别名；别名解析到同一项，不进入 ABI/符号名 |
| `@inline` | 函数 | 内联提示 |
| `@instantiate(T1, T2, ...)` | 泛型函数、泛型实现 | 在定义包内强制生成列出的具体实例（控制预编译与代码体积） |
| `@export(abi="...", name="...")` | 自由函数 | 导出外部入口：ABI 名与稳定 ASCII 符号名 |
| `@link_name("...")` | `extern` 函数/静态项 | 指定外部 ASCII 符号名 |
| `@link(kind="static"\|"dynamic", name="...")` | `extern` 块 | 链接库声明 |
| `@entry(kind)` | 根模块自由函数 | 入口：`main`、`bare`、`task`、`script`（见 `10-modules-entry`；不提供字节码/VM 目标） |
| `@abort_on_unwind` | `extern` 导出函数 | 边界处显式中止而非展开（见 `06-errors`、`08-ffi`） |
| `@fast_math` | 函数 | 显式放宽 IEEE 754（见 `09-numerics-strings`） |
| `@reflect` | 类型定义 | 按需生成运行时类型信息（见 `09-numerics-strings`） |
| `@proc_macro` | 过程宏包中的自由函数 | 标记过程宏入口（见 `07-generics-traits-macros`） |
| `@allow(lint)`、`@warn(lint)`、`@deny(lint)` | 项、语句 | 调整 lint 级别 |
| `@deprecated(note="...")` | 项 | 使用处给出废弃诊断 |

- 属性参数按各属性文法解析；未知属性 `LI-ATTR-0001`，非法参数 `LI-ATTR-0002`。
- 属性**不得**改变文法，**不得**引入新关键字；除 `@cfg` 与 `@bilingual` 外，属性不改变名字解析。`@bilingual` 只在同一命名空间注册别名，不改变项身份、布局或符号名，规则见 `docs/bilingual/`。

> **说明（非规范）**：属性位置错误与未知属性、非法参数使用不同的稳定错误码；`@cfg` 的删除语义见 `11-conditional-compilation`，不匹配节点仍须可解析。

### 3.9 公共非终结符（REQ-GRAM-18，原 §9）

```
path            = [ "::" ] path_segment { "::" path_segment } ;
path_segment    = IDENT | "super" | "self" | "crate" | "Self" ;
literal         = INTEGER_LITERAL | FLOAT_LITERAL | CHAR_LITERAL | BYTE_LITERAL
                | STRING_LITERAL | BYTE_STRING_LITERAL | C_STRING_LITERAL
                | RAW_STRING_LITERAL | RAW_BYTE_STRING_LITERAL | RAW_C_STRING_LITERAL
                | "true" | "false" ;
token_tree      = 平衡的任意记号序列（括号/方括号/花括号必须配对），用于宏规则与宏调用；
                  其内部允许 `$` 元变量与重复记号 `$( ... ) sep *`、`$( ... ) sep +`、`$( ... ) sep ?`。
```

## 4. 流程

本章描述使用本规格的操作流程，不新增语义规则。

1. 读入记号流，按项文法构建 AST。
2. 按语句与块文法解析可执行结构。
3. 按优先级与结合性解析表达式（§5 的表）。
4. 解析模式、常量表达式与属性，报告语法错误并恢复。

- **REQ-GRAM-40**：实现**必须**按上述流程顺序执行本规格；任一步失败不得产出被验收的构建产物。

## 5. 错误码

- **ERR-GRAM-01**：本文列出的错误行为**必须**以 §5 所示或[错误码注册表](../diagnostics/codes.zh-CN.md)登记的稳定错误码报告；未登记错误码不得出现在发布构建中。

### 5.1 解析错误（ERR-GRAM-01，原 §10）

解析错误使用稳定错误码（`LI-PARSE-*`、`LI-ATTR-*`）。错误恢复**必须**保证：单个错误不会导致无限循环；报告位置**必须**指向首个无法继续的记号；恢复后的后续错误**不得**产生与首个错误矛盾的诊断。解析器**必须**在 `--error-limit`（默认 100）处停止。

> **说明（非规范）**：错误恢复策略（同步点、丢弃记号范围等）可由实现选择，只要满足上述三条硬性保证与错误上限。诊断格式与错误码注册见 `docs/diagnostics/`。

## 6. 权限

本模块不定义运行时能力，也不新增权限种类。

- **REQ-GRAM-60**：本文条款不得被解释为授予文件、网络、进程或环境变量访问权限；权限授予、声明与强制以[权限模型](../permissions/README.zh-CN.md)为准。

## 7. 量化指标

| 指标 | 目标 | 测量方法 | 样本量 | 口径 | 回退条件 |
|---|---|---|---|---|---|
| 成对条款与标题 | 中英条款 ID 集合相等，标题深度序列一致 | 运行 §9 中的检查脚本 | 全量文档 | 精确计数，缺失即失败 | 任一不一致即门禁失败 |
| 错误码引用 | 正文引用的错误码均在注册表登记 | 运行 §9 中的检查脚本 | 全量错误码 | 精确计数 | 存在未登记码即门禁失败 |
| 性能阈值 | 本文不设数值性能阈值 | 由[基准规范](../benchmarks/README.zh-CN.md)的 `BENCH-*` 条款给出 | 按基准规范 | 按基准规范 | 未实测不得声称通过 |

- **BENCH-GRAM-01**：本文条款数 14 条、契约小节 9 节，中英两侧数量**必须**相等；测量方法为 §9 的脚本计数，样本为全量文档，回退条件为计数不等即失败。

## 8. 兼容版本

- 本文档冻结于 M0（`spec_version: 0.1.0`，状态 `frozen`）；语义变更只能由新 edition 引入，并至少提前一个 edition 给出废弃警告。
- 错误码与错误行为在 1.0.0 前保持稳定；新增或改变错误码**必须**更新[错误码注册表](../diagnostics/codes.zh-CN.md)并保持中英成对。
- **REQ-GRAM-80**：版本变化**必须**按[门禁规范](../gates/README.zh-CN.md)记录证据；未在目标矩阵声明的目标不得被声称为已支持。

## 9. 验收用例

| 用例 | 类型 | 测试 | 通过标准 |
|---|---|---|---|
| AC-GRAM-01 | 自动化脚本 | 运行本节检查脚本比较中英两侧条款 ID、验收用例 ID 与标题深度序列 | 输出 `ok=True` |
| AC-GRAM-02 | 明确测试项 | 对 §9 列出的每个公共非终结符至少有一条接受用例与一条拒绝用例 | 用例全部通过，无未预期失败 |
| AC-GRAM-03 | 自动化脚本 | 检查正文所有错误码均在注册表登记 | 未登记错误码 0 个 |

### 9.1 验证关注点

以下为验收关注点（非规范）：

1. 文法必须接受所有符合 §2–§9 的构造，并拒绝违例如：无可见性的项或结构体字段、空语句 `;`、非法的 `async const fn`、`impl` 无 `for` 时省略可见性的成员、非 `pub(pkg)`/`pub(super)` 形式的父级可见性。
2. 优先级与结合性必须有正反用例覆盖，包括显式溢出运算符（`+?` 等）与 `as` 的相邻层级。
3. `expr_no_struct` 在 `if`/`while` 条件与 `match` 被匹配表达式处必须表现为预期的解析限制。
4. 解析器错误恢复必须可测试：单错误不循环、位置指向首个无法继续的记号、后续诊断不与首错矛盾，并在 `--error-limit` 处停止。
5. 属性位置与属性名校验应分别命中 `LI-ATTR-0001`、`LI-ATTR-0002`、`LI-ATTR-0003`。

### 9.2 验收检查脚本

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
