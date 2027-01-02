// 中文：基准内核的 Rust 参考实现：分支密集循环（n=250000）。
// English: Rust reference for the benchmark kernel: branch-heavy loop (n=250000).
fn branch_work(n: i32) -> i32 {
    let mut acc: i32 = 0;
    let mut i: i32 = 0;
    while i < n {
        if i % 5 == 0 {
            acc += 1;
        } else if i % 3 == 0 {
            acc += 3;
        } else if i % 7 == 0 {
            acc += 5;
        } else if i % 2 == 0 {
            acc += 2;
        } else {
            acc += 1;
        }
        if acc > 1_000_000 {
            acc -= 1_000_000;
        }
        i += 1;
    }
    acc
}

fn main() {
    std::process::exit(branch_work(250_000) % 251);
}
