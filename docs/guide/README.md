# li Language Guide: Practical Syntax

English | [简体中文](README.zh-CN.md)

This guide shows the syntax that the current compiler accepts and the commands needed to compile and run programs. It is a practical companion to the normative language specification in [`docs/specification/language/`](../specification/language/README.md); where the specification describes a broader language than the compiler implements, this guide states the current boundary.

## 1. Build and Run

After installing a release or building from source (see [`docs/development/README.md`](../development/README.md)), write a source file and run:

```sh
li check hello.li
li build hello.li -o hello
./hello
echo $?
```

A minimal program:

```li
@entry(main)
pub fn main() -> i32 {
    return 42;
}
```

`li check` runs the front end and semantic checks without producing a binary. `li build` emits a statically linked native executable for x86_64 Linux by default.

The same minimal program in Chinese keywords:

```li
@entry(main)
公开 函 主() -> i32 {
    返回 42;
}
```

## 2. Source Items, Visibility, and Keywords

- Top-level items require explicit visibility: `pub` or `priv`.
- The entry function is marked with `@entry(main)` and returns `i32` or `()`.
- Comments use `//` to end of line; bilingual documentation comments are supported by the specification and tooling.
- Chinese and English keywords map to the same token kinds and may be mixed. Examples: `fn` / `函`, `pub` / `公开`, `priv` / `私有`, `let` / `令`, `mut` / `可变`, `if` / `若`, `else` / `否则`, `while` / `当`, `return` / `返回`, `struct` / `结构`, `extern` / `外部`.

```li
公开 函 主() -> i32 {
    令 甲: i32 = 10;
    令 乙: i32 = 32;
    返回 甲 + 乙;
}
```

## 3. Types and Literals

| Type | Literal examples | Notes |
|---|---|---|
| `i32` | `42`, `0xFF`, `1_000` | Default integer type |
| `bool` | `true`, `false` | Logical `!`, `&&`, `\|\|` and comparisons |
| `()` | `()` | Unit value |
| `f32` | `1.5f32` | Single-precision floating point |
| `f64` | `1.5`, `2.5e-3` | Double-precision floating point; unsuffixed float literals default to `f64` |

Floating-point arithmetic supports `+`, `-`, `*`, `/`, unary `-`, and comparisons `==`, `!=`, `<`, `<=`, `>`, `>=` with IEEE NaN behavior. The `%` operator is integer-only.

## 4. Variables and Control Flow

```li
@entry(main)
pub fn main() -> i32 {
    let mut sum: i32 = 0;
    let mut i: i32 = 0;
    while i < 10 {
        i = i + 1;
        if i % 2 == 0 {
            continue;
        }
        if i > 7 {
            break;
        }
        sum = sum + i;
    }
    return sum;
}
```

The same program in Chinese keywords:

```li
@entry(main)
公开 函 主() -> i32 {
    令 可变 和: i32 = 0;
    令 可变 甲: i32 = 0;
    当 甲 < 10 {
        甲 = 甲 + 1;
        若 甲 % 2 == 0 {
            继续;
        }
        若 甲 > 7 {
            跳出;
        }
        和 = 和 + 甲;
    }
    返回 和;
}
```

- `let x: T = value;` declares an immutable local; `let mut x: T = value;` allows assignment.
- `if` / `else if` / `else`, `while`, `loop`, `break`, and `continue` are supported.
- Blocks use `{ }`; statements end with `;`.

## 5. Functions and Recursion

```li
priv fn fact(n: i32) -> i32 {
    if n <= 1 {
        return 1;
    }
    return n * fact(n - 1);
}

@entry(main)
pub fn main() -> i32 {
    return fact(4);
}
```

The same program in Chinese keywords:

```li
私有 函 阶乘(n: i32) -> i32 {
    若 n <= 1 {
        返回 1;
    }
    返回 n * 阶乘(n - 1);
}

@entry(main)
公开 函 主() -> i32 {
    返回 阶乘(4);
}
```

Functions may be recursive. Parameters and return types are written explicitly; unit-returning functions may omit the `-> ()` annotation.

## 6. Structs

```li
pub struct Point {
    pub x: i32,
    pub y: i32,
}

@entry(main)
pub fn main() -> i32 {
    let mut p: Point = Point { x: 10, y: 32 };
    p.x = p.x + 5;
    return p.x + p.y - 5;
}
```

The same program in Chinese keywords:

```li
公开 结构 点 {
    公开 横: i32,
    公开 纵: i32,
}

@entry(main)
公开 函 主() -> i32 {
    令 可变 p: 点 = 点 { 横: 10, 纵: 32 };
    p.横 = p.横 + 5;
    返回 p.横 + p.纵 - 5;
}
```

Current struct support: scalar fields (`i32`, `bool`, `f32`, `f64`), nested structs with scalar leaves, local variables, struct literals in `let` initializers, field reads, and mutable field assignments. Struct parameters and returns and arrays inside structs are not implemented yet.

## 7. Fixed-Size Arrays

```li
@entry(main)
pub fn main() -> i32 {
    let mut a: [i32; 3] = [1, 2, 3];
    a[1] = a[0] + a[2];
    let f: [f64; 2] = [1.5, 2.5];
    if f[0] + f[1] != 4.0 {
        return 1;
    }
    return a[1] * 10 + 2;
}
```

The same program in Chinese keywords:

```li
@entry(main)
公开 函 主() -> i32 {
    令 可变 甲: [i32; 3] = [1, 2, 3];
    甲[1] = 甲[0] + 甲[2];
    令 浮: [f64; 2] = [1.5, 2.5];
    若 浮[0] + 浮[1] != 4.0 {
        返回 1;
    }
    返回 甲[1] * 10 + 2;
}
```

Current array support: fixed-size arrays of scalar types, local array literals in `let` initializers, and dynamic-index reads/writes. Array parameters/returns and slices are not implemented yet.

## 8. FFI Declarations

External functions are declared in an `extern` block and called from `unsafe` code:

```li
extern "C" {
    fn external_add(a: i32, b: i32) -> i32;
}
```

The compiler checks ABI names and signatures; see [`docs/specification/language/08-ffi.en.md`](../specification/language/08-ffi.en.md). FFI calls require `unsafe` in safe code.

## 9. Diagnostics and Tools

- `li check file.li` reports stable diagnostic codes such as `LI-TYPE-0001` (type mismatch) or `LI-PARSE-0003` (syntax error).
- `li ast file.li`, `li ir file.li`, `li fmt file.li`, `li lint file.li`, and `li doc file.li` inspect or format a program.
- Error codes are registered in [`docs/specification/diagnostics/codes.en.md`](../specification/diagnostics/codes.en.md).

## 10. Current Limits

The compiler implements a subset of the specification. The following are specified but not yet implemented in the compiler:

- `char` execution, references, raw pointers, borrows, tuples, and generics
- strings, string literals, and string operations
- array parameters/returns and slices
- struct parameters/returns and structs containing arrays
- traits, enums, unions, macros, and pattern matching

See [`docs/architecture/README.md`](../architecture/README.md) §6 for the authoritative implementation boundary.

## 11. Chinese Keywords and Full Chinese Program

Every keyword has a Chinese spelling that maps to the same token kind; English and Chinese may be mixed in one file. Types (`i32`, `bool`, `f32`, `f64`), operators (`+`, `-`, `*`, `/`, `%`, `==`, `!=`, `<`, `<=`, `>`, `>=`, `&&`, `||`, `!`), and attributes such as `@entry(main)` keep their ASCII spelling. Identifiers may be Chinese.

| English | Chinese | English | Chinese |
|---|---|---|---|
| `pub` | `公开` | `priv` | `私有` |
| `fn` | `函` | `let` | `令` |
| `mut` | `可变` | `if` | `若` |
| `else` | `否则` | `while` | `当` |
| `loop` | `循环` | `break` | `跳出` |
| `continue` | `继续` | `return` | `返回` |
| `struct` | `结构` | `extern` | `外部` |
| `unsafe` | `不安全` | `true` | `真` |
| `false` | `假` | | |

The complete program below uses only Chinese keywords, Chinese identifiers, structs, arrays, loops, recursion, and floating-point values:

```li
公开 结构 点 {
    公开 横: i32,
    公开 纵: i32,
}

私有 函 阶乘(n: i32) -> i32 {
    若 n <= 1 {
        返回 1;
    }
    返回 n * 阶乘(n - 1);
}

@entry(main)
公开 函 主() -> i32 {
    令 可变 和: i32 = 0;
    令 可变 甲: i32 = 0;
    当 甲 < 4 {
        甲 = 甲 + 1;
        若 甲 == 2 {
            继续;
        }
        和 = 和 + 甲;
    }
    令 可变 数: [i32; 3] = [1, 2, 3];
    数[1] = 数[0] + 数[2];
    令 可变 p: 点 = 点 { 横: 10, 纵: 32 };
    p.横 = p.横 + 5;
    令 真值: bool = 真;
    若 真值 && 和 == 8 {
        返回 p.横 + p.纵 - 5;
    }
    返回 0;
}
```

Mixed spelling is legal: `公开 fn 主() -> i32 { 令 x: i32 = 1; return x; }` compiles to the same AST and IR as the pure English or pure Chinese form.
