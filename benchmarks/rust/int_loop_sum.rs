// 中文：基准内核的 Rust 参考实现：整数循环求和，累加 i % 97（n=500000）。
// English: Rust reference for the benchmark kernel: integer loop accumulating i % 97 (n=500000).
fn loop_sum(n: i32) -> i32 {
    let mut acc: i32 = 0;
    let mut i: i32 = 1;
    while i <= n {
        acc += i % 97;
        i += 1;
    }
    acc
}

fn main() {
    std::process::exit(loop_sum(500_000) % 251);
}
