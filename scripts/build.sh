#!/bin/sh
# 中文：构建 li 编译器试点（M1）与词法单元测试。
# English: Build the li compiler pilot (M1) and lexer unit tests.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BUILD_DIR=${BUILD_DIR:-"$ROOT/build"}
CC=${CC:-cc}
CFLAGS=${CFLAGS:-"-std=c11 -O2 -g -Wall -Wextra -Wpedantic -Werror"}

mkdir -p "$BUILD_DIR"

"$CC" $CFLAGS -I"$ROOT/include" \
    "$ROOT/src/base.c" "$ROOT/src/lexer.c" "$ROOT/src/parser.c" \
    "$ROOT/src/sema.c" "$ROOT/src/codegen_aarch64.c" "$ROOT/src/main.c" \
    -o "$BUILD_DIR/li"

"$CC" $CFLAGS -I"$ROOT/include" \
    "$ROOT/src/base.c" "$ROOT/src/lexer.c" "$ROOT/tests/test_lexer.c" \
    -o "$BUILD_DIR/test_lexer"

echo "built $BUILD_DIR/li and $BUILD_DIR/test_lexer"
