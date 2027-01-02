#!/bin/sh
# 中文：M4 原生 x86_64 端到端冒烟：用自研后端/链接器构建 20 个总分类 L0 用例并核对 ELF 头与入口返回值。
# English: M4 native x86_64 end-to-end smoke: build the 20 top-level domain L0 cases with the self-built backend/linker and check ELF headers and entry return values.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BUILD_DIR=${BUILD_DIR:-"$ROOT/build"}
LI=${LI_BIN:-"$BUILD_DIR/li"}
SMOKE="$ROOT/tests/smoke"
MANIFEST="$SMOKE/manifest.txt"
OUT="$BUILD_DIR/test-out/native-smoke"
mkdir -p "$OUT"

pass=0
fail=0
skipped=0
domains=0

# 中文：优先在 x86_64 Linux 上直接执行；在 aarch64 开发机上仅在显式安装 qemu-x86_64 时用于功能测试，不进入交付物或生成路径。
# English: Prefer direct execution on x86_64 Linux; on an aarch64 development host, use qemu-x86_64 only when installed for functional testing, never in deliverables or the generation path.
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

while IFS=' ' read -r domain expected file; do
    case "${domain:-}" in
        ""|\#*) continue ;;
    esac
    domains=$((domains + 1))
    bin="$OUT/$domain"
    if ! "$LI" build "$SMOKE/$file" -o "$bin"; then
        echo "FAIL $domain: build failed"
        fail=$((fail + 1))
        continue
    fi
    if ! elf_x86_64 "$bin"; then
        echo "FAIL $domain: output is not an x86_64 ELF executable"
        fail=$((fail + 1))
        continue
    fi
    if [ "$RUN_MODE" = "skip" ]; then
        echo "SKIP $domain (built x86_64 ELF; host cannot execute it directly)"
        skipped=$((skipped + 1))
        continue
    fi
    set +e
    if [ "$RUN_MODE" = "qemu" ]; then
        qemu-x86_64 "$bin"
    else
        "$bin"
    fi
    code=$?
    set -e
    if [ "$code" -eq "$expected" ]; then
        echo "PASS $domain (exit $code, $RUN_MODE)"
        pass=$((pass + 1))
    else
        echo "FAIL $domain: exit $code, expected $expected"
        fail=$((fail + 1))
    fi
done < "$MANIFEST"

if [ "$domains" -ne 20 ]; then
    echo "FAIL domain count: $domains, expected 20"
    fail=$((fail + 1))
fi

echo "$pass passed, $fail failed, $skipped skipped, $domains domains ($RUN_MODE)"
[ "$fail" -eq 0 ]
