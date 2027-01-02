#!/bin/sh
# 中文：端到端测试：用自研 x86_64 后端生成原生 ELF，核对 ELF 头、入口退出码与诊断码。
# English: End-to-end tests: emit native ELF with the self-built x86_64 backend and check ELF headers, entry exit codes, and diagnostic codes.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BUILD_DIR=${BUILD_DIR:-"$ROOT/build"}
LI=${LI_BIN:-"$BUILD_DIR/li"}
CASES="$ROOT/tests/cases"
OUT="$BUILD_DIR/test-out"
mkdir -p "$OUT"

pass=0
fail=0
skipped=0

# 中文：x86_64 Linux 主机直接执行；aarch64 等 Linux 开发主机仅在存在 qemu-x86_64 时执行（测试工具，不进入交付物/生成路径）；其他宿主只验证构建与 ELF 头。
# English: Execute directly on x86_64 Linux; Linux development hosts such as aarch64 execute only when qemu-x86_64 exists (test tooling, not a deliverable/generation dependency); other hosts only verify builds and ELF headers.
RUN_MODE=skip
if [ "$(uname -s)" = "Linux" ] && [ "$(uname -m)" = "x86_64" ]; then
    RUN_MODE=direct
elif [ "$(uname -s)" = "Linux" ] && command -v qemu-x86_64 >/dev/null 2>&1; then
    RUN_MODE=qemu
fi

elf_x86_64() {
    [ "$(od -An -tx1 -N 20 "$1" | tr -d ' \n')" = \
      "7f454c4602010100000000000000000002003e00" ]
}

# 中文：run_ok <名称> <期望退出码> <源码>
# English: run_ok <name> <expected-exit> <source>
run_ok() {
    name=$1
    expected=$2
    src=$3
    if ! "$LI" build "$CASES/$src" -o "$OUT/$name"; then
        echo "FAIL $name: build failed"
        fail=$((fail + 1))
        return
    fi
    if ! elf_x86_64 "$OUT/$name"; then
        echo "FAIL $name: output is not an x86_64 ELF executable"
        fail=$((fail + 1))
        return
    fi
    if [ "$RUN_MODE" = "skip" ]; then
        echo "SKIP $name (built x86_64 ELF; host cannot execute it directly)"
        skipped=$((skipped + 1))
        return
    fi
    set +e
    if [ "$RUN_MODE" = "qemu" ]; then
        qemu-x86_64 "$OUT/$name"
    else
        "$OUT/$name"
    fi
    code=$?
    set -e
    if [ "$code" -eq "$expected" ]; then
        echo "PASS $name (exit $code, $RUN_MODE)"
        pass=$((pass + 1))
    else
        echo "FAIL $name: exit $code, expected $expected"
        fail=$((fail + 1))
    fi
}

# 中文：run_err <名称> <期望诊断码> <源码>
# English: run_err <name> <expected-diag-code> <source>
run_err() {
    name=$1
    code=$2
    src=$3
    set +e
    output=$("$LI" check "$CASES/$src" 2>&1)
    status=$?
    set -e
    if [ "$status" -eq 1 ] && printf '%s' "$output" | grep -q "$code"; then
        echo "PASS $name ($code)"
        pass=$((pass + 1))
    else
        echo "FAIL $name: status $status, output: $output"
        fail=$((fail + 1))
    fi
}

run_ok return42 42 return42.li
run_ok params 42 params.li
run_ok recursion 120 recursion.li
run_ok control 215 control.li
run_ok chinese 33 chinese.li
run_ok loop 77 loop.li
run_ok equiv_en 16 equiv_en.li
run_ok equiv_zh 16 equiv_zh.li
run_ok m4_arith 42 m4_arith.li
run_ok m5_regalloc 187 m5_regalloc.li
run_ok m5_inline 42 m5_inline.li
run_ok m5_const_divmod 42 m5_const_divmod.li
run_ok f64_arith 42 f64_arith.li
run_ok f32_arith 42 f32_arith.li
run_ok struct_basic 42 struct_basic.li
run_ok array_basic 42 array_basic.li
run_ok nested_struct 42 nested_struct.li
run_ok array_dynamic 42 array_dynamic.li

run_err type_mismatch LI-TYPE-0001 err_type.li
run_err undeclared LI-NAME-0001 err_name.li
run_err parse LI-PARSE-0003 err_parse.li
run_err no_entry LI-MOD-0005 err_entry.li
run_err immutable LI-OWN-0001 err_immut.li
run_err use_after_move LI-OWN-0001 err_use_after_move.li
run_err unsafe LI-UNSAFE-0001 err_unsafe.li

# 中文：中英文拼写必须导出相同的 AST 与 IR。
# English: Chinese and English spellings must export identical AST and IR.
if "$LI" ast "$CASES/equiv_en.li" > "$OUT/equiv_en.ast" &&
   "$LI" ast "$CASES/equiv_zh.li" > "$OUT/equiv_zh.ast" &&
   cmp -s "$OUT/equiv_en.ast" "$OUT/equiv_zh.ast"; then
    echo "PASS ast_equiv"
    pass=$((pass + 1))
else
    echo "FAIL ast_equiv"
    fail=$((fail + 1))
fi

if "$LI" ir "$CASES/equiv_en.li" > "$OUT/equiv_en.ir" &&
   "$LI" ir "$CASES/equiv_zh.li" > "$OUT/equiv_zh.ir" &&
   cmp -s "$OUT/equiv_en.ir" "$OUT/equiv_zh.ir"; then
    echo "PASS ir_equiv"
    pass=$((pass + 1))
else
    echo "FAIL ir_equiv"
    fail=$((fail + 1))
fi

# 中文：非终端默认不输出进度；--progress 在非终端逐阶段打印百分比，并按 --lang 切换中英文文本。先清理上一轮遗留的缓存文件，确保走冷编译路径。
# English: Progress is off by default when not a terminal; --progress prints per-stage percentages and switches Chinese/English text via --lang. Stale cache files are removed first so the cold path is exercised.
rm -f "$OUT/progress_default.liinc" "$OUT/progress_en.liinc" "$OUT/progress_zh.liinc"
set +e
default_progress_out=$("$LI" build "$CASES/return42.li" -o "$OUT/progress_default" 2>&1)
default_progress_status=$?
progress_en=$("$LI" build --progress --lang en "$CASES/return42.li" -o "$OUT/progress_en" 2>&1)
progress_en_status=$?
progress_zh=$("$LI" build --progress --lang zh-CN "$CASES/return42.li" -o "$OUT/progress_zh" 2>&1)
progress_zh_status=$?
set -e
if [ "$default_progress_status" -eq 0 ] && [ -z "$default_progress_out" ] &&
   [ "$progress_en_status" -eq 0 ] &&
   printf '%s' "$progress_en" | grep -q '^\[  0%\] reading source$' &&
   printf '%s' "$progress_en" | grep -q '^\[ 73%\] optimizing$' &&
   printf '%s' "$progress_en" | grep -q '^\[100%\] done$' &&
   [ "$progress_zh_status" -eq 0 ] &&
   printf '%s' "$progress_zh" | grep -q '^\[  0%\] 读取源码$' &&
   printf '%s' "$progress_zh" | grep -q '^\[ 73%\] IR 优化$' &&
   printf '%s' "$progress_zh" | grep -q '^\[100%\] 完成$'; then
    echo "PASS build_progress"
    pass=$((pass + 1))
else
    echo "FAIL build_progress: status $default_progress_status/$progress_en_status/$progress_zh_status, output: [$default_progress_out] | [$progress_en] | [$progress_zh]"
    fail=$((fail + 1))
fi

# 中文：生成路径不得依赖 PATH 中的系统 C 工具链/链接器；空 PATH 下仍须生成有效 x86_64 ELF。
# English: The generation path must not depend on system C tools/linkers on PATH; it must still emit a valid x86_64 ELF with an empty PATH.
if PATH=/nonexistent "$LI" build "$CASES/return42.li" -o "$OUT/return42_nopath" &&
   elf_x86_64 "$OUT/return42_nopath"; then
    echo "PASS build_without_path"
    pass=$((pass + 1))
else
    echo "FAIL build_without_path"
    fail=$((fail + 1))
fi

# 中文：增量编译缓存：首次冷建写缓存；源码未变时整图命中；修改单个函数体后按 IR 哈希复用其余函数并保证语义不变；--no-cache 关闭缓存。
# English: Incremental-compile cache: the first cold build writes the cache; an unchanged source hits the whole image; editing one function body reuses the rest by IR hash with unchanged semantics; --no-cache disables the cache.
incr_dir="$OUT/incr"
rm -rf "$incr_dir"
mkdir -p "$incr_dir"
cat > "$incr_dir/a.li" <<'LI_SRC'
@entry(main)
pub fn main() -> i32 {
    let mut x: i32 = 0;
    let mut i: i32 = 0;
    while i < 10 {
        x = x + add1(i);
        i = i + 1;
    }
    if x / 7 == 9 { return x % 100; }
    return 200;
}
priv fn add1(v: i32) -> i32 {
    return v + 1;
}
LI_SRC
incr_fail=0
# 中文：expect_run <程序> <期望退出码>：直接核对退出码而非 stdout。
# English: expect_run <binary> <expected exit>: checks the exit code, not stdout.
expect_run() {
    "$1"
    [ $? -eq "$2" ]
}
if "$LI" build "$incr_dir/a.li" -o "$incr_dir/a.bin" &&
   "$LI" build --progress "$incr_dir/a.li" -o "$incr_dir/a.bin" 2> "$incr_dir/img.log" &&
   printf '%s' "$(cat "$incr_dir/img.log")" | grep -q 'cache: image hit' &&
   expect_run "$incr_dir/a.bin" 200; then
    :
else
    incr_fail=$((incr_fail + 1))
fi
# 中文：原地修改 add1 的函数体（v + 1 -> v + 2）并在同一输出路径重建：内联使调用方 IR 一并失效（缓存键按优化后 IR 哈希，正确性优先），语义变为 65。
# English: edit add1's body in place (v + 1 -> v + 2) and rebuild to the same output path: inlining also invalidates callers' IR (the cache key is the optimized-IR hash, correctness first), and semantics change to 65.
sed -i 's/return v + 1;/return v + 2;/' "$incr_dir/a.li"
if "$LI" build --progress "$incr_dir/a.li" -o "$incr_dir/a.bin" 2> "$incr_dir/incr.log" &&
   printf '%s' "$(cat "$incr_dir/incr.log")" | grep -q 'cache: [0-9]*/2 functions reused' &&
   expect_run "$incr_dir/a.bin" 65; then
    :
else
    incr_fail=$((incr_fail + 1))
fi
# 中文：再次重建（源码未变）必须整图命中且产物一致。
# English: rebuilding again (unchanged source) must hit the whole image and produce the same artifact.
if "$LI" build --progress "$incr_dir/a.li" -o "$incr_dir/a.bin" 2> "$incr_dir/img2.log" &&
   printf '%s' "$(cat "$incr_dir/img2.log")" | grep -q 'cache: image hit' &&
   expect_run "$incr_dir/a.bin" 65; then
    :
else
    incr_fail=$((incr_fail + 1))
fi
if "$LI" build --no-cache "$incr_dir/a.li" -o "$incr_dir/c.bin" &&
   expect_run "$incr_dir/c.bin" 65 &&
   [ ! -e "$incr_dir/c.bin.liinc" ]; then
    :
else
    incr_fail=$((incr_fail + 1))
fi
if [ "$incr_fail" -eq 0 ]; then
    echo "PASS build_cache"
    pass=$((pass + 1))
else
    echo "FAIL build_cache: $incr_fail sub-checks failed"
    fail=$((fail + 1))
fi

# 中文：超出 M1 IR 子集的 M2 语法在 build 路径必须显式失败并报告，不得静默生成产物。
# English: M2 syntax outside the M1 IR subset must fail explicitly and report on the build path, never silently emitting an artifact.
rm -f "$OUT/unsupported"
set +e
unsupported_output=$("$LI" build "$CASES/err_unsupported.li" -o "$OUT/unsupported" 2>&1)
unsupported_status=$?
set -e
if [ "$unsupported_status" -eq 2 ] &&
   printf '%s' "$unsupported_output" | grep -q "IR lowering unsupported" &&
   [ ! -e "$OUT/unsupported" ]; then
    echo "PASS build_unsupported"
    pass=$((pass + 1))
else
    echo "FAIL build_unsupported: status $unsupported_status, output: $unsupported_output"
    fail=$((fail + 1))
fi

# 中文：@cfg 条件编译（LI-SPEC-LANG-110）：项级/语句级/@cfg_attr 删除语义与显式构建配置；
# 假分支含有语义错误须被删除而不报错，谓词错误命中 LI-CFG-0001/0002。
# English: @cfg conditional compilation (LI-SPEC-LANG-110): item/statement/@cfg_attr deletion
# semantics and explicit build config; semantic errors in dead branches must be ignored,
# while predicate errors hit LI-CFG-0001/0002.
rm -f "$OUT/cfg" "$OUT/cfg_feature" "$OUT/cfg_err"
if "$LI" build --no-cache "$CASES/cfg.li" -o "$OUT/cfg" &&
   { [ "$RUN_MODE" != direct ] || expect_run "$OUT/cfg" 42; }; then
    echo "PASS cfg"
    pass=$((pass + 1))
else
    echo "FAIL cfg"
    fail=$((fail + 1))
fi
if "$LI" build --no-cache --cfg-feature simd "$CASES/cfg_feature.li" -o "$OUT/cfg_feature" &&
   { [ "$RUN_MODE" != direct ] || expect_run "$OUT/cfg_feature" 42; }; then
    echo "PASS cfg_feature"
    pass=$((pass + 1))
else
    echo "FAIL cfg_feature"
    fail=$((fail + 1))
fi
set +e
cfg_err_output=$("$LI" check "$CASES/cfg_err.li" 2>&1)
cfg_err_status=$?
cfg_feat_err_output=$("$LI" check "$CASES/cfg_feature.li" 2>&1)
cfg_feat_err_status=$?
set -e
if [ "$cfg_err_status" -eq 1 ] &&
   printf '%s' "$cfg_err_output" | grep -q "LI-CFG-0001" &&
   [ "$cfg_feat_err_status" -eq 1 ] &&
   printf '%s' "$cfg_feat_err_output" | grep -q "LI-CFG-0002"; then
    echo "PASS cfg_diag"
    pass=$((pass + 1))
else
    echo "FAIL cfg_diag: $cfg_err_output / $cfg_feat_err_output"
    fail=$((fail + 1))
fi

# 中文：M7 FFI 与 C 兼容层套件（C 运行时自测、C ABI 正例、FFI 诊断、接口描述校验、oracle 黄金向量）。
# English: M7 FFI and C compatibility suite (C runtime self-tests, C ABI positive cases, FFI diagnostics, interface-description checks, oracle golden vectors).
if LI_BIN="$LI" BUILD_DIR="$BUILD_DIR" sh "$ROOT/tests/run_ffi_tests.sh" > "$OUT/ffi_suite.log" 2>&1; then
    echo "PASS ffi_suite"
    pass=$((pass + 1))
else
    echo "FAIL ffi_suite"
    cat "$OUT/ffi_suite.log"
    fail=$((fail + 1))
fi

echo "$pass passed, $fail failed, $skipped skipped ($RUN_MODE)"
[ "$fail" -eq 0 ]
