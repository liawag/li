// 中文：基准内核的 Rust 参考实现：递归斐波那契 fib(24)，入口返回 fib(24) % 251。
// English: Rust reference for the benchmark kernel: recursive Fibonacci fib(24); entry returns fib(24) % 251.
fn fib(n: i32) -> i32 {
    if n < 2 {
        return n;
    }
    fib(n - 1) + fib(n - 2)
}

fn main() {
    std::process::exit(fib(24) % 251);
}
