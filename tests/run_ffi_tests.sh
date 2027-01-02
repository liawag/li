#!/bin/sh
# 中文：M7 FFI 与 C 兼容层专项测试：C 标准库/POSIX 运行时自测、C ABI 正例、FFI 诊断、接口描述校验、
# 空 PATH 生成路径、黄金向量与宿主 C oracle 交叉核对。
# English: M7 FFI and C compatibility suite: C stdlib/POSIX runtime self-tests, C ABI positive cases,
# FFI diagnostics, interface-description checks, empty-PATH generation path, and golden vectors cross-checked
# against the host C oracle (test-time only; never in li's generation path).
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BUILD_DIR=${BUILD_DIR:-"$ROOT/build"}
LI=${LI_BIN:-"$BUILD_DIR/li"}
FFI_DIR="$ROOT/tests/ffi"
CASES="$ROOT/tests/cases"
OUT="$BUILD_DIR/ffi-test-out"
mkdir -p "$OUT"

pass=0
fail=0

ok() {
    echo "PASS $1"
    pass=$((pass + 1))
}

bad() {
    echo "FAIL $1: $2"
    fail=$((fail + 1))
}

RUN_MODE=skip
if [ "$(uname -s)" = "Linux" ] && [ "$(uname -m)" = "x86_64" ]; then
    RUN_MODE=direct
elif [ "$(uname -s)" = "Linux" ] && command -v qemu-x86_64 >/dev/null 2>&1; then
    RUN_MODE=qemu
fi

# 中文：run_ok <名称> <期望退出码> <源码>：构建并运行 x86_64 原生产物。
# English: run_ok <name> <expected exit> <source>: build and run the native x86_64 artifact.
run_ok() {
    name=$1
    expected=$2
    src=$3
    if ! "$LI" build --no-cache "$src" -o "$OUT/$name" > "$OUT/$name.build.log" 2>&1; then
        bad "$name" "build failed: $(cat "$OUT/$name.build.log")"
        return
    fi
    if [ "$RUN_MODE" = "skip" ]; then
        ok "$name (built only)"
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
        ok "$name (exit $code)"
    else
        bad "$name" "exit $code, expected $expected"
    fi
}

# 中文：run_diag <名称> <期望诊断码> <源码> [额外参数...]。
# English: run_diag <name> <expected diag code> <source> [extra args...].
run_diag() {
    name=$1
    code=$2
    src=$3
    shift 3
    set +e
    output=$("$LI" check "$@" "$src" 2>&1)
    status=$?
    set -e
    if [ "$status" -eq 1 ] && printf '%s' "$output" | grep -q "$code"; then
        ok "$name ($code)"
    else
        bad "$name" "status $status, expected $code, output: $output"
    fi
}

run_ok ffi_core 42 "$FFI_DIR/ffi_core.li"
run_ok ffi_cabi 42 "$FFI_DIR/ffi_cabi.li"
run_ok ffi_unwind 42 "$FFI_DIR/ffi_unwind.li"
run_ok ffi_std 42 "$FFI_DIR/ffi_std.li"

run_diag ffi_abi LI-FFI-0001 "$CASES/ffi_err_abi.li"
run_diag ffi_target LI-FFI-0001 "$CASES/ffi_err_target.li" --target aarch64-unknown-linux-gnu
run_diag ffi_symbol LI-FFI-0002 "$CASES/ffi_err_dup.li"
run_diag ffi_dup LI-FFI-0002 "$CASES/ffi_err_dup_name.li"
run_diag ffi_type LI-FFI-0003 "$CASES/ffi_err_type.li"
run_diag ffi_variadic LI-FFI-0004 "$CASES/ffi_err_variadic.li"
run_diag ffi_overflow LI-FFI-0006 "$CASES/ffi_err_overflow.li"
run_diag ffi_dynamic LI-FFI-0010 "$CASES/ffi_err_dynamic.li"
run_diag ffi_unwind_boundary LI-FFI-0020 "$CASES/ffi_err_unwind.li"

# 中文：接口描述字段完整性、确定性、--ffi-check 匹配与篡改拒绝（LI-FFI-0008）。
# English: Interface-description field completeness, determinism, --ffi-check match, and tamper rejection (LI-FFI-0008).
if "$LI" ffi-desc "$FFI_DIR/ffi_cabi.li" > "$OUT/desc1.txt" &&
   "$LI" ffi-desc "$FFI_DIR/ffi_cabi.li" > "$OUT/desc2.txt" &&
   cmp -s "$OUT/desc1.txt" "$OUT/desc2.txt" &&
   grep -q '^li-ffi-interface 1$' "$OUT/desc1.txt" &&
   grep -q '^package [0-9a-f]\{16\}$' "$OUT/desc1.txt" &&
   grep -q '^target x86_64-unknown-linux-gnu$' "$OUT/desc1.txt" &&
   grep -q '^abi-version 1$' "$OUT/desc1.txt" &&
   grep -q '^export ffi_mix C (i32:4,i32:4,i32:4,i32:4,i32:4,i32:4)->i32 layout\[endian=little,ret=4\] boundary=forbid-unwind link=static$' "$OUT/desc1.txt" &&
   grep -q '^import ffi_sum8 C ' "$OUT/desc1.txt" &&
   grep -q '^hash [0-9a-f]\{16\}$' "$OUT/desc1.txt"; then
    ok ffi_desc_fields
else
    bad ffi_desc_fields "descriptor missing required fields or non-deterministic"
fi

if "$LI" build --no-cache --ffi-check "$OUT/desc1.txt" "$FFI_DIR/ffi_cabi.li" -o "$OUT/ffi_check_ok" > "$OUT/chk.log" 2>&1; then
    ok ffi_desc_match
else
    bad ffi_desc_match "$(cat "$OUT/chk.log")"
fi

sed 's/^hash .*/hash 0000000000000000/' "$OUT/desc1.txt" > "$OUT/desc_bad_hash.txt"
set +e
bad_out=$("$LI" build --no-cache --ffi-check "$OUT/desc_bad_hash.txt" "$FFI_DIR/ffi_cabi.li" -o "$OUT/ffi_check_bad" 2>&1)
bad_st=$?
set -e
if [ "$bad_st" -eq 1 ] && printf '%s' "$bad_out" | grep -q 'LI-FFI-0008'; then
    ok ffi_desc_mismatch
else
    bad ffi_desc_mismatch "status $bad_st, output: $bad_out"
fi

sed 's/^abi-version 1$/abi-version 2/' "$OUT/desc1.txt" > "$OUT/desc_bad_abi.txt"
set +e
bad_out=$("$LI" build --no-cache --ffi-check "$OUT/desc_bad_abi.txt" "$FFI_DIR/ffi_cabi.li" -o "$OUT/ffi_check_bad2" 2>&1)
bad_st=$?
set -e
if [ "$bad_st" -eq 1 ] && printf '%s' "$bad_out" | grep -q 'LI-FFI-0008'; then
    ok ffi_desc_abi_mismatch
else
    bad ffi_desc_abi_mismatch "status $bad_st, output: $bad_out"
fi

# 中文：含 FFI 的程序生成路径不得依赖 PATH 中的 C 工具链/链接器（自研运行时对象全机器码）。
# English: FFI program generation must not depend on C tools/linkers on PATH (the runtime object is all machine code).
nopath_ok=0
if PATH=/nonexistent "$LI" build --no-cache "$FFI_DIR/ffi_cabi.li" -o "$OUT/ffi_nopath" > "$OUT/nopath.log" 2>&1; then
    if [ "$RUN_MODE" = "skip" ]; then
        nopath_ok=1
    else
        set +e
        "$OUT/ffi_nopath"
        code=$?
        set -e
        if [ "$code" -eq 42 ]; then
            nopath_ok=1
        fi
    fi
fi
if [ "$nopath_ok" -eq 1 ]; then
    ok ffi_without_path
else
    bad ffi_without_path "$(cat "$OUT/nopath.log")"
fi

# 中文：黄金向量与宿主 C oracle 交叉核对（宿主 C 编译器仅测试期用于 oracle，不进入生成路径）。
# English: Golden vectors cross-checked with the host C oracle (host C compiler used for the oracle only at test time, never in the generation path).
if command -v cc >/dev/null 2>&1; then
    if cc -O2 -o "$OUT/c_oracle" "$FFI_DIR/c_oracle.c" > "$OUT/oracle_build.log" 2>&1 &&
       "$OUT/c_oracle" > "$OUT/oracle_raw.txt" &&
       grep -v '^#' "$OUT/oracle_raw.txt" > "$OUT/oracle_out.txt" &&
       grep -v '^#' "$FFI_DIR/c_abi_vectors.txt" > "$OUT/oracle_expected.txt" &&
       diff -u "$OUT/oracle_expected.txt" "$OUT/oracle_out.txt" > "$OUT/oracle_diff.log" 2>&1; then
        ok ffi_oracle
    else
        bad ffi_oracle "oracle mismatch: $(cat "$OUT/oracle_diff.log" "$OUT/oracle_build.log" 2>/dev/null)"
    fi
else
    echo "SKIP ffi_oracle (no host C compiler)"
fi

echo "FFI: $pass passed, $fail failed ($RUN_MODE)"
[ "$fail" -eq 0 ]
