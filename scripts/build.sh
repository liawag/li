#!/bin/sh
# 中文：使用 Clang + CMake 配置、构建并测试 li（M3）。
# English: Configure, build, and test li (M3) with Clang + CMake.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BUILD_DIR=${BUILD_DIR:-"$ROOT/build"}
CC=${CC:-clang}
BUILD_TYPE=${CMAKE_BUILD_TYPE:-RelWithDebInfo}

if ! command -v "$CC" >/dev/null 2>&1; then
    echo "error: clang not found: $CC (install Clang or set CC)" >&2
    exit 1
fi

cmake -S "$ROOT" -B "$BUILD_DIR" \
    -DCMAKE_C_COMPILER="$CC" \
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE"
cmake --build "$BUILD_DIR" --parallel
ctest --test-dir "$BUILD_DIR" --output-on-failure

echo "built and tested with $CC in $BUILD_DIR"
