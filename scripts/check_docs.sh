#!/bin/sh
# 中文：运行仓库文档质量门禁检查脚本。
# English: Run the repository documentation quality gate check script.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
exec python3 "$ROOT/scripts/check_docs.py" "$@"
