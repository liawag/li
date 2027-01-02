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

# 中文：非终端默认不输出进度；--progress 在非终端逐阶段打印百分比，并按 --lang 切换中英文文本。
# English: Progress is off by default when not a terminal; --progress prints per-stage percentages and switches Chinese/English text via --lang.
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

echo "$pass passed, $fail failed, $skipped skipped ($RUN_MODE)"
[ "$fail" -eq 0 ]
