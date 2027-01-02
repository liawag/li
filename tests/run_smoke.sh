#!/bin/sh
# 中文：20 个总分类 L0 语义冒烟测试：用开发期 IR 解释器运行固定输入用例并核对期望返回值。
# English: L0 semantic smoke tests for the 20 top-level domains: run fixed-input cases with the development-time IR interpreter and check expected return values.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BUILD_DIR=${BUILD_DIR:-"$ROOT/build"}
INTERP=${LI_INTERP:-"$BUILD_DIR/li_interp"}
SMOKE="$ROOT/tests/smoke"
MANIFEST="$SMOKE/manifest.txt"

pass=0
fail=0
domains=0

while IFS=' ' read -r domain expected file; do
    case "${domain:-}" in
        ""|\#*) continue ;;
    esac
    domains=$((domains + 1))
    set +e
    output=$("$INTERP" "$SMOKE/$file" 2>&1)
    status=$?
    set -e
    if [ "$status" -eq 0 ] && [ "$output" = "exit $expected" ]; then
        echo "PASS $domain ($output)"
        pass=$((pass + 1))
    else
        echo "FAIL $domain: status $status, output: $output, expected: exit $expected"
        fail=$((fail + 1))
    fi
done < "$MANIFEST"

if [ "$domains" -ne 20 ]; then
    echo "FAIL domain count: $domains, expected 20"
    fail=$((fail + 1))
fi

echo "$pass passed, $fail failed, $domains domains"
[ "$fail" -eq 0 ]
