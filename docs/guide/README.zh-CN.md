# li 语言指南：实用语法

简体中文 | [English](README.md)

本指南说明当前编译器实际接受的语法，以及编译和运行程序所需的命令。它是[`docs/specification/language/`](../specification/language/README.zh-CN.md) 中规范性语言规范的实用配套文档；当规范描述的语言范围大于当前实现时，本指南说明当前边界。

## 1. 构建与运行

安装发布版本或从源码构建后（见[`docs/development/README.zh-CN.md`](../development/README.zh-CN.md)），编写源文件并运行：

```sh
li check hello.li
li build hello.li -o hello
./hello
echo $?
```

最小程序：

```li
@entry(main)
pub fn main() -> i32 {
    return 42;
}
```

`li check` 只运行前端与语义检查，不生成二进制。`li build` 默认生成 x86_64 Linux 的静态链接原生可执行文件。

## 2. 源码条目、可见性与关键字

- 顶层条目必须显式声明可见性：`pub` 或 `priv`。
- 入口函数使用 `@entry(main)` 标记，返回 `i32` 或 `()`。
- 注释使用 `//` 直到行尾；规范与工具链支持双语文档注释。
- 中英文关键字映射到同一 token 种类，可以混写。例如：`fn` / `函`、`pub` / `公开`、`priv` / `私有`、`let` / `令`、`mut` / `可变`、`if` / `若`、`else` / `否则`、`while` / `当`、`return` / `返回`、`struct` / `结构`、`extern` / `外部`。

```li
公开 函 主() -> i32 {
    令 甲: i32 = 10;
    令 乙: i32 = 32;
    返回 甲 + 乙;
}
```

## 3. 类型与字面量

| 类型 | 字面量示例 | 说明 |
|---|---|---|
| `i32` | `42`、`0xFF`、`1_000` | 默认整数类型 |
| `bool` | `true`、`false` | 支持逻辑 `!`、`&&`、`\|\|` 与比较 |
| `()` | `()` | 单元值 |
| `f32` | `1.5f32` | 单精度浮点数 |
| `f64` | `1.5`、`2.5e-3` | 双精度浮点数；无后缀浮点字面量默认为 `f64` |

浮点运算支持 `+`、`-`、`*`、`/`、一元 `-`，以及带 IEEE NaN 语义的比较 `==`、`!=`、`<`、`<=`、`>`、`>=`。`%` 运算符仅支持整数。

## 4. 变量与控制流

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

- `let x: T = value;` 声明不可变局部变量；`let mut x: T = value;` 允许赋值。
- 支持 `if` / `else if` / `else`、`while`、`loop`、`break` 与 `continue`。
- 代码块使用 `{ }`；语句以 `;` 结尾。

## 5. 函数与递归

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

函数支持递归。参数与返回类型显式书写；返回单元的函数可以省略 `-> ()` 标注。

## 6. 结构体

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

当前结构体支持：标量字段（`i32`、`bool`、`f32`、`f64`）、局部变量、`let` 初始化中的结构体字面量、字段读取与可变字段赋值。结构体参数与返回值、嵌套结构体、结构体内的数组尚未实现。

## 7. 定长数组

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

当前数组支持：标量类型的定长数组、`let` 初始化中的局部数组字面量、常量下标读写。动态下标、数组参数/返回值与切片尚未实现。

## 8. FFI 声明

外部函数在 `extern` 块中声明，并在 `unsafe` 代码中调用：

```li
extern "C" {
    fn external_add(a: i32, b: i32) -> i32;
}
```

编译器检查 ABI 名与签名；详见[`docs/specification/language/08-ffi.zh-CN.md`](../specification/language/08-ffi.zh-CN.md)。安全代码中的 FFI 调用需要 `unsafe`。

## 9. 诊断与工具

- `li check file.li` 报告稳定诊断码，例如 `LI-TYPE-0001`（类型不匹配）或 `LI-PARSE-0003`（语法错误）。
- `li ast file.li`、`li ir file.li`、`li fmt file.li`、`li lint file.li` 与 `li doc file.li` 可检查或格式化程序。
- 错误码登记在[`docs/specification/diagnostics/codes.zh-CN.md`](../specification/diagnostics/codes.zh-CN.md)。

## 10. 当前限制

编译器实现了规范的一个子集。以下内容已在规范中定义，但尚未在编译器中实现：

- `char` 执行、引用、裸指针、借用、元组与泛型
- 字符串、字符串字面量与字符串操作
- 动态数组下标、数组参数/返回值与切片
- 结构体参数/返回值、嵌套结构体与结构体内的数组
- trait、enum、union、宏与模式匹配

权威实现边界见[`docs/architecture/README.zh-CN.md`](../architecture/README.zh-CN.md) 第 6 节。
