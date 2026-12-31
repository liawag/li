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

## 1. 记号约定

EBNF：`[ x ]` 可选，`{ x }` 零次或多次，`( x | y )` 分组，`"x"` 终结符（关键字按 `01-lexical` 的同一记号种类匹配，中英等价）。`IDENT` 为标识符，`STRING`/`INTEGER_LITERAL`/`FLOAT_LITERAL` 等为字面量记号，`<...>` 为属性相关输入。`path`、`generic_args`、`literal`、`token_tree` 在 §9 给出。

- 块使用显式定界符 `{ }`；不使用缩进定界。
- 每个项、结构体字段**必须**有显式可见性（`01-lexical` §4 的关键字 `pub`、`pub(pkg)`、`pub(super)` 或 `priv`）；枚举变体、trait 成员、trait 实现成员**不得**写可见性。
- 模块、语句、表达式、模式均无隐式分号插入。

## 2. 源文件与项

```
file            = { item } ;
item            = { attribute } visibility item_kind ;
visibility      = "pub" [ "(" ( "pkg" | "super" ) ")" ] | "priv" ;
item_kind       = fn_item | struct_item | enum_item | union_item | trait_item | impl_item
                | type_item | const_item | static_item | mod_item | use_item
                | macro_item | extern_block | exception_item | init_item ;
```

### 2.1 函数与参数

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
- `throws` 子句只允许在启用异常特性的包中书写（见 06）。

### 2.2 结构体、枚举、联合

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

### 2.3 trait 与 impl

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

### 2.4 类型别名、常量、静态项

```
type_item       = "type" IDENT [ generics ] "=" type [ where_clause ] ";" ;
const_item      = "const" IDENT ":" type "=" expr ";" ;
static_item     = "static" [ "mut" ] IDENT ":" type "=" expr ";" ;
```

### 2.5 模块、导入、宏、外部块、异常、初始化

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

- `extern` 块的 ABI 字符串**必须**是已定义 ABI 名（见 08）。
- 一个模块至多一个 `init` 项。
- `use_tree` 的 `self` 关键字用于导入当前模块本身：`use a::b::{self, c};`。

## 3. 泛型、约束与类型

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

- `impl Trait` 只允许作为函数参数类型或返回类型；`dyn` 只允许出现在指针/引用之后或作为类型实参（必须可对象化，见 03）。
- 泛型实参位置的常量表达式（数组长度、`const` 参数）按 §7 检查；裸整数在无约束的数组长度位置推断为 `usize`。
- `?` 放宽约束在 0.1.0 只允许 `?Sized`。
- 泛型参数默认值、特化（specialization）在 0.1.0 不支持。

## 4. 语句与块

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

## 5. 表达式与优先级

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
- 闭包单参数且无类型标注时可以省略 `| |` 吗？**不可以**；闭包始终写 `|...|`（零参数为 `||`）。
- `a +? b` 等检查运算的结果类型是 `Option<T>`；`a +% b` 等包装、`a +| b` 等饱和结果为 `T`（见 09）。
- 赋值的左侧必须是位置表达式（变量、字段、索引、解引用）；复合赋值左侧只求值一次。
- `try` 表达式**必须**至少有一个 `catch` 子句；`catch` 子句按书写顺序尝试；最后可以有无类型标注的兜底 `catch`。
- 区间表达式只允许作为 `for` 的迭代对象、切片索引或显式期望区间类型的上下文；浮点区间允许。
- `break 'label expr` 中 `'label` 必须指向外层循环标签；带值 `break` 只允许用于 `loop`。
- 结构体字面量更新语法 `..base` 中，剩余字段从 `base` 移动/复制；`base` 中已显式给出的字段不再从 `base` 取值。

## 6. 模式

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

- 模式匹配必须穷尽（见 03）；`_` 绑定不引入名字；`..` 在元组/切片/结构体模式中匹配剩余部分，至多一次。
- 字面量模式的类型由被匹配值推断；范围模式 `a..b` 为半开区间，`a..=b` 为闭区间。
- `@` 绑定把整个子模式绑定到名字；`ref`/`ref mut` 以引用方式绑定。

## 7. 常量表达式

常量表达式用于数组长度、常量泛型实参、枚举判别值、关联常量与 `const` 项初始化。**允许**的形式：字面量、路径引用常量/关联常量、块（仅含 `let` 绑定、纯运算、调用 `const fn`、常量控制流）、运算与转换、元组/数组/结构体构造、`if`/`match`、`loop`。**禁止**：IO、FFI 调用、`unsafe` 操作、访问可变静态项、浮点位模式重解释、依赖运行时地址的运算。在 CTFE 中超出资源上限是编译错误（`LI-CTFE-*`，见 07）。

## 8. 内建属性

属性**必须**出现在下列允许位置；其他位置出现合法属性是 `LI-ATTR-0003`。

| 属性 | 允许位置 | 语义 |
|---|---|---|
| `@test`、`@bench`、`@snapshot` | 自由函数（无参数、返回 `()`） | 测试/基准/快照入口；默认不编入生产二进制 |
| `@cfg(pred)` | 项、语句、匹配臂 | 结构化条件编译（见 11） |
| `@cfg_attr(pred, attr)` | 项、语句、匹配臂 | 谓词为真时等价于写 `attr` |
| `@repr(...)` | 结构体、枚举、联合 | 布局：`C`、`li-stable`、`packed`、`packed(N)`、`transparent`、整型判别式 |
| `@derive(Trait, ...)` | 结构体、枚举、联合 | 编译器内建派生（非过程宏），如 `Copy`、`Clone`、`Debug`、`Eq`、`Serialize`、`Deserialize` |
| `@bilingual("alias")` | 项、固有实现成员、trait 成员 | 为公开 API 声明另一语言拼写的别名；别名解析到同一项，不进入 ABI/符号名 |
| `@inline` | 函数 | 内联提示 |
| `@instantiate(T1, T2, ...)` | 泛型函数、泛型实现 | 在定义包内强制生成列出的具体实例（控制预编译与代码体积） |
| `@export(abi="...", name="...")` | 自由函数 | 导出外部入口：ABI 名与稳定 ASCII 符号名 |
| `@link_name("...")` | `extern` 函数/静态项 | 指定外部 ASCII 符号名 |
| `@link(kind="static"\|"dynamic", name="...")` | `extern` 块 | 链接库声明 |
| `@entry(kind)` | 根模块自由函数 | 入口：`main`、`bare`、`task`、`script`（见 10；不提供字节码/VM 目标） |
| `@abort_on_unwind` | `extern` 导出函数 | 边界处显式中止而非展开（见 06、08） |
| `@fast_math` | 函数 | 显式放宽 IEEE 754（见 09） |
| `@reflect` | 类型定义 | 按需生成运行时类型信息（见 09） |
| `@proc_macro` | 过程宏包中的自由函数 | 标记过程宏入口（见 07） |
| `@allow(lint)`、`@warn(lint)`、`@deny(lint)` | 项、语句 | 调整 lint 级别 |
| `@deprecated(note="...")` | 项 | 使用处给出废弃诊断 |

- 属性参数按各属性文法解析；未知属性 `LI-ATTR-0001`，非法参数 `LI-ATTR-0002`。
- 属性**不得**改变文法，**不得**引入新关键字；除 `@cfg` 与 `@bilingual` 外，属性不改变名字解析。`@bilingual` 只在同一命名空间注册别名，不改变项身份、布局或符号名，规则见 `spec/bilingual/`。

## 9. 公共非终结符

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

## 10. 解析错误

解析错误使用稳定错误码（`LI-PARSE-*`、`LI-ATTR-*`）。错误恢复**必须**保证：单个错误不会导致无限循环；报告位置**必须**指向首个无法继续的记号；恢复后的后续错误**不得**产生与首个错误矛盾的诊断。解析器**必须**在 `--error-limit`（默认 100）处停止。
