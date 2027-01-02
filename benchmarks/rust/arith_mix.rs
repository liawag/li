// 中文：基准内核的 Rust 参考实现：算术混合循环（n=200000）。
// English: Rust reference for the benchmark kernel: arithmetic-mix loop (n=200000).
fn arith(n: i32) -> i32 {
    let mut acc: i32 = 3;
    let mut i: i32 = 1;
    while i <= n {
        acc = (acc * 3 + i) % 1_000_003;
        acc += (i / 7) % 13;
        i += 1;
    }
    acc
}

fn main() {
    std::process::exit(arith(200_000) % 251);
}
