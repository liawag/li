#!/bin/sh
# 中文：负向诊断测试：用开发期 IR 解释器前端运行例句并核对稳定错误码与非零退出码。
# English: Negative diagnostic tests: run cases through the development-time IR interpreter frontend and check stable error codes and non-zero exit status.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BUILD_DIR=${BUILD_DIR:-"$ROOT/build"}
INTERP=${LI_INTERP:-"$BUILD_DIR/li_interp"}
MANIFEST="$ROOT/tests/diagnostics/manifest.txt"

pass=0
fail=0

while IFS=' ' read -r name code path; do
    case "${name:-}" in
        ""|\#*) continue ;;
    esac
    set +e
    output=$("$INTERP" "$ROOT/$path" 2>&1)
    status=$?
    set -e
    if [ "$status" -eq 1 ] && printf '%s' "$output" | grep -q "$code"; then
        echo "PASS $name ($code)"
        pass=$((pass + 1))
    else
        echo "FAIL $name: status $status, expected $code, output: $output"
        fail=$((fail + 1))
    fi
done < "$MANIFEST"

echo "$pass passed, $fail failed"
[ "$fail" -eq 0 ]
