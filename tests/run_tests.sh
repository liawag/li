#!/bin/sh
# 中文：端到端测试：构建 li 程序为原生 ELF 并检查退出码与诊断码。
# English: End-to-end tests: build li programs as native ELF and check exit codes and diagnostic codes.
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

# 中文：仅 AArch64 Linux 主机可执行当前自研 ELF 后端产物。
# English: Only AArch64 Linux hosts can execute current self-built ELF backend artifacts.
CAN_EXEC=0
if [ "$(uname -s)" = "Linux" ] && [ "$(uname -m)" = "aarch64" ]; then
    CAN_EXEC=1
fi

# 中文：run_ok <名称> <期望退出码> <源码>
# English: run_ok <name> <expected-exit> <source>
run_ok() {
    name=$1
    expected=$2
    src=$3
    if [ "$CAN_EXEC" -ne 1 ]; then
        if "$LI" build "$CASES/$src" -o "$OUT/$name"; then
            echo "SKIP $name (host cannot execute AArch64 ELF; build succeeded)"
            skipped=$((skipped + 1))
        else
            echo "FAIL $name: build failed"
            fail=$((fail + 1))
        fi
        return
    fi
    if ! "$LI" build "$CASES/$src" -o "$OUT/$name"; then
        echo "FAIL $name: build failed"
        fail=$((fail + 1))
        return
    fi
    set +e
    "$OUT/$name"
    code=$?
    set -e
    if [ "$code" -eq "$expected" ]; then
        echo "PASS $name (exit $code)"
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

echo "$pass passed, $fail failed, $skipped skipped"
[ "$fail" -eq 0 ]
