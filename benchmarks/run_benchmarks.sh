#!/bin/sh
# 中文：M5 基准运行脚本：编译并校验 li 与 C 内核，重复计时并按 Tukey IQR 规则剔除离群样本后输出中位数/最小值/均值、保留与剔除样本数及机器/CPU/编译器元数据。
# English: M5 benchmark runner: compile and verify li and C kernels, time repeated executions, remove Tukey IQR outliers, and report median/min/mean, kept/outlier counts, and machine/CPU/compiler metadata.
# 中文：仅使用 POSIX shell、核心工具与 python3 标准库；不访问网络；默认产物写入 benchmarks/build 或 BENCH_BUILD_DIR 指定的目录。
# English: Uses only POSIX shell, core utilities, and the python3 standard library; performs no network access; outputs default to benchmarks/build or BENCH_BUILD_DIR.
# 中文：跨架构宿主上的 qemu 用户态执行器仅用于功能/回归冒烟，不是 VM，也不是正式验收环境；正式 M5/M10 门禁须在 4 核/8GB 基准机直接执行。
# English: On cross-architecture hosts, the qemu user-mode executor is used for functional/regression smoke only; it is not a VM and not a formal acceptance environment; the formal M5/M10 gate must run directly on the 4-core/8GB benchmark host.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
MANIFEST="$ROOT/manifest.tsv"
LI_BIN=${LI_BIN:-"$ROOT/../build/li"}
CC=${CC:-cc}
CFLAGS=${CFLAGS:--O3}
SAMPLES=${SAMPLES:-30}
WARMUPS=${WARMUPS:-5}
BUILD_DIR=${BENCH_BUILD_DIR:-"$ROOT/build"}
TAB=$(printf '\t')

usage() {
    cat <<'EOF'
Usage / 用法: run_benchmarks.sh [-h|--help]

Environment / 环境变量:
  LI_BIN           li compiler executable (default: ../build/li) / li 编译器可执行文件
  CC               C compiler executable (default: cc) / C 编译器可执行文件
  CFLAGS           C compiler flags (default: -O3) / C 编译选项
  SAMPLES          timed samples per implementation (default: 30) / 每个实现的计时样本数
  WARMUPS          warmup executions per implementation (default: 5) / 每个实现的预热次数
  BENCH_BUILD_DIR  artifact/result directory (default: benchmarks/build) / 产物与结果目录
EOF
}

case "${1:-}" in
    -h|--help)
        usage
        exit 0
        ;;
    "")
        ;;
    *)
        echo "error: unknown argument: $1" >&2
        usage >&2
        exit 2
        ;;
esac

case "$SAMPLES" in
    ''|*[!0-9]*)
        echo "error: SAMPLES must be a positive integer: $SAMPLES" >&2
        exit 2
        ;;
esac
if [ "$SAMPLES" -lt 1 ]; then
    echo "error: SAMPLES must be >= 1: $SAMPLES" >&2
    exit 2
fi

case "$WARMUPS" in
    ''|*[!0-9]*)
        echo "error: WARMUPS must be a non-negative integer: $WARMUPS" >&2
        exit 2
        ;;
esac

if [ ! -x "$LI_BIN" ] && ! command -v "$LI_BIN" >/dev/null 2>&1; then
    echo "error: LI_BIN is not executable: $LI_BIN" >&2
    exit 127
fi
if ! command -v "$CC" >/dev/null 2>&1; then
    echo "error: C compiler not found: $CC" >&2
    exit 127
fi
if ! command -v python3 >/dev/null 2>&1; then
    echo "error: python3 not found" >&2
    exit 127
fi
if [ ! -f "$MANIFEST" ]; then
    echo "error: manifest not found: $MANIFEST" >&2
    exit 1
fi

mkdir -p "$BUILD_DIR"
BUILD_DIR=$(CDPATH= cd -- "$BUILD_DIR" && pwd)
BIN_LI="$BUILD_DIR/bin/li"
BIN_C="$BUILD_DIR/bin/c"
RESULTS_DIR="$BUILD_DIR/results"
RAW_DIR="$RESULTS_DIR/raw"
RESULTS_TSV="$RESULTS_DIR/results.tsv"
COMPARISON_TSV="$RESULTS_DIR/comparison.tsv"
SUMMARY_TXT="$RESULTS_DIR/summary.txt"
METADATA_TXT="$RESULTS_DIR/metadata.txt"
mkdir -p "$BIN_LI" "$BIN_C" "$RAW_DIR"

host_arch=$(uname -m)
case "$host_arch" in
    x86_64)
        host_elf=3e00
        ;;
    aarch64|arm64)
        host_elf=b700
        ;;
    *)
        host_elf=""
        ;;
esac

elf_machine() {
    od -An -tx1 -j18 -N2 "$1" 2>/dev/null | tr -d '[:space:]'
}

wrapper_for() {
    w_bin=$1
    w_arch=$(elf_machine "$w_bin")
    if [ -n "$host_elf" ] && [ "$w_arch" = "$host_elf" ]; then
        printf ''
        return 0
    fi
    case "$w_arch" in
        3e00)
            if ! command -v qemu-x86_64 >/dev/null 2>&1; then
                echo "error: x86_64 ELF $w_bin cannot run on $host_arch without qemu-x86_64" >&2
                return 127
            fi
            printf 'qemu-x86_64'
            ;;
        b700)
            if ! command -v qemu-aarch64 >/dev/null 2>&1; then
                echo "error: aarch64 ELF $w_bin cannot run on $host_arch without qemu-aarch64" >&2
                return 127
            fi
            printf 'qemu-aarch64'
            ;;
        *)
            echo "error: unsupported ELF machine bytes '$w_arch' for $w_bin" >&2
            return 126
            ;;
    esac
}

verify_exit() {
    v_label=$1
    v_expected=$2
    v_prefix=$3
    v_bin=$4
    set +e
    if [ -n "$v_prefix" ]; then
        "$v_prefix" "$v_bin"
    else
        "$v_bin"
    fi
    v_status=$?
    set -e
    if [ "$v_status" -ne "$v_expected" ]; then
        echo "error: verify $v_label: exit status $v_status, expected $v_expected" >&2
        exit 1
    fi
    echo "VERIFY $v_label exit=$v_status expected=$v_expected"
}

time_impl() {
    t_name=$1
    t_impl=$2
    t_expected=$3
    t_bin=$4
    t_prefix=$5
    t_raw="$RAW_DIR/${t_name}_${t_impl}.tsv"
    if [ -n "$t_prefix" ]; then
        t_runner=$t_prefix
        t_stats=$(python3 -B "$ROOT/bench_timer.py" time --samples "$SAMPLES" --warmups "$WARMUPS" --expected "$t_expected" --label "$t_name/$t_impl" --raw "$t_raw" --wrap "$t_prefix" -- "$t_bin") || exit $?
    else
        t_runner=direct
        t_stats=$(python3 -B "$ROOT/bench_timer.py" time --samples "$SAMPLES" --warmups "$WARMUPS" --expected "$t_expected" --label "$t_name/$t_impl" --raw "$t_raw" -- "$t_bin") || exit $?
    fi
    set -- $t_stats
    if [ "$#" -ne 5 ]; then
        echo "error: unexpected timer output for $t_name/$t_impl: $t_stats" >&2
        exit 1
    fi
    t_min=$1
    t_median=$2
    t_mean=$3
    t_kept=$4
    t_outliers=$5
    printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
        "$t_name" "$t_impl" "$t_expected" "$SAMPLES" "$t_kept" "$t_outliers" \
        "$t_min" "$t_median" "$t_mean" "$t_runner" "$t_raw" >> "$RESULTS_TSV"
    echo "TIMING $t_name $t_impl median_s=$t_median min_s=$t_min mean_s=$t_mean samples=$SAMPLES kept=$t_kept outliers=$t_outliers runner=$t_runner"
}

write_metadata() {
    m_timestamp=$(date -u +%Y-%m-%dT%H:%M:%SZ)
    m_uname_s=$(uname -s)
    m_host_arch=$(uname -m)
    m_kernel=$(uname -r)
    m_uname_a=$(uname -a)
    m_cpu=$(sed -n 's/^model name[[:space:]]*:[[:space:]]*//p; s/^Hardware[[:space:]]*:[[:space:]]*//p; s/^Processor[[:space:]]*:[[:space:]]*//p' /proc/cpuinfo 2>/dev/null | sed -n '1p')
    if [ -z "$m_cpu" ]; then
        m_cpu=unknown
    fi
    m_mem=$(sed -n 's/^MemTotal:[[:space:]]*//p' /proc/meminfo 2>/dev/null | sed -n '1p')
    if [ -z "$m_mem" ]; then
        m_mem=unknown
    fi
    m_cores=$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo unknown)
    m_storage=$(df -P "$BUILD_DIR" 2>/dev/null | sed -n '2p')
    if [ -z "$m_storage" ]; then
        m_storage=unknown
    fi
    m_li_version=$("$LI_BIN" --version 2>&1 | sed -n '1p')
    m_cc_version=$("$CC" --version 2>&1 | sed -n '1p')
    if [ -z "$m_li_version" ]; then
        m_li_version=unknown
    fi
    if [ -z "$m_cc_version" ]; then
        m_cc_version=unknown
    fi
    {
        printf 'timestamp_utc=%s\n' "$m_timestamp"
        printf 'uname_s=%s\n' "$m_uname_s"
        printf 'host_arch=%s\n' "$m_host_arch"
        printf 'kernel_release=%s\n' "$m_kernel"
        printf 'uname_a=%s\n' "$m_uname_a"
        printf 'cpu_model=%s\n' "$m_cpu"
        printf 'logical_cpus=%s\n' "$m_cores"
        printf 'mem_total=%s\n' "$m_mem"
        printf 'storage_df=%s\n' "$m_storage"
        printf 'thread_count=%s\n' '1 (serial single-process sampling; no parallel benchmarks)'
        printf 'li_bin=%s\n' "$LI_BIN"
        printf 'li_version=%s\n' "$m_li_version"
        printf 'li_build_args=%s\n' 'build <li_source> -o <output>'
        printf 'cc=%s\n' "$CC"
        printf 'cc_version=%s\n' "$m_cc_version"
        printf 'cflags=%s\n' "$CFLAGS"
        printf 'c_compile_flags=%s\n' "-std=c11 $CFLAGS"
        printf 'c_march_native=%s\n' 'not-run (-O3 -march=native comparison variant not executed by this scaffold)'
        printf 'rust_reference=%s\n' 'not-run (no Rust implementations in this microkernel scaffold)'
        printf 'samples=%s\n' "$SAMPLES"
        printf 'warmups=%s\n' "$WARMUPS"
        printf 'manifest=%s\n' "$MANIFEST"
        printf 'manifest_entries=%s\n' "$entry_count"
        printf 'suite_scope=%s\n' 'M5 microkernel scaffold: semantic-equivalence kernels over the current i32/bool/unit subset; spec/benchmarks §4.2 v1 suite is not yet implemented or verified'
        printf 'build_dir=%s\n' "$BUILD_DIR"
        printf 'results_dir=%s\n' "$RESULTS_DIR"
        printf 'raw_data_dir=%s\n' "$RAW_DIR"
        printf 'timing_method=%s\n' 'python3 time.perf_counter wall-clock around each process invocation'
        printf 'timing_scope=%s\n' 'serial single-process samples; stdout/stderr discarded; warmups discarded'
        printf 'outlier_rule=%s\n' 'Tukey IQR fences [Q1-1.5*IQR, Q3+1.5*IQR] in bench_timer.py; fewer than 4 samples or zero IQR keeps all; raw samples retained with kept flags'
        printf 'formal_gate_status=%s\n' 'not-evaluated (measurement scaffold; formal M5/M10 gate requires 4-core/8GB benchmark host per spec/benchmarks)'
    } > "$METADATA_TXT"
}

entry_count=0
while IFS="$TAB" read -r name expected input li_src c_src extra; do
    case "${name:-}" in
        ""|\#*|kernel)
            continue
            ;;
    esac
    entry_count=$((entry_count + 1))
done < "$MANIFEST"
if [ "$entry_count" -lt 1 ]; then
    echo "error: manifest has no benchmark entries: $MANIFEST" >&2
    exit 1
fi

write_metadata
printf 'kernel\timpl\texpected\tsamples\tkept_samples\toutliers\tmin_s\tmedian_s\tmean_s\trunner\traw_data\n' > "$RESULTS_TSV"

processed=0
seen_names="|"
while IFS="$TAB" read -r name expected input li_src c_src extra; do
    case "${name:-}" in
        ""|\#*|kernel)
            continue
            ;;
    esac
    if [ -n "${extra:-}" ]; then
        echo "error: manifest row has extra fields: $name" >&2
        exit 2
    fi
    case "$name" in
        *[!A-Za-z0-9_.-]*)
            echo "error: invalid kernel name: $name" >&2
            exit 2
            ;;
    esac
    case "$seen_names" in
        *"|$name|"*)
            echo "error: duplicate kernel name in manifest: $name" >&2
            exit 2
            ;;
    esac
    seen_names="$seen_names$name|"
    case "$expected" in
        ''|*[!0-9]*)
            echo "error: invalid expected_exit for $name: $expected" >&2
            exit 2
            ;;
    esac
    if [ "$expected" -gt 255 ]; then
        echo "error: expected_exit out of POSIX 0..255 range for $name: $expected" >&2
        exit 2
    fi
    if [ -z "${input:-}" ] || [ -z "${li_src:-}" ] || [ -z "${c_src:-}" ]; then
        echo "error: incomplete manifest row for $name" >&2
        exit 2
    fi
    if [ ! -f "$ROOT/$li_src" ]; then
        echo "error: li source not found: $ROOT/$li_src" >&2
        exit 1
    fi
    if [ ! -f "$ROOT/$c_src" ]; then
        echo "error: C source not found: $ROOT/$c_src" >&2
        exit 1
    fi
    out_li="$BIN_LI/$name"
    out_c="$BIN_C/$name"
    echo "BUILD $name input=$input li=$li_src c=$c_src"
    if ! "$LI_BIN" build "$ROOT/$li_src" -o "$out_li"; then
        echo "error: li build failed for $name" >&2
        exit 1
    fi
    if [ ! -x "$out_li" ]; then
        echo "error: li output is missing or not executable: $out_li" >&2
        exit 1
    fi
    if ! "$CC" -std=c11 $CFLAGS "$ROOT/$c_src" -o "$out_c"; then
        echo "error: C build failed for $name" >&2
        exit 1
    fi
    if [ ! -x "$out_c" ]; then
        echo "error: C output is missing or not executable: $out_c" >&2
        exit 1
    fi
    prefix_li=$(wrapper_for "$out_li") || exit $?
    prefix_c=$(wrapper_for "$out_c") || exit $?
    verify_exit "$name/li" "$expected" "$prefix_li" "$out_li"
    verify_exit "$name/c" "$expected" "$prefix_c" "$out_c"
    time_impl "$name" "li" "$expected" "$out_li" "$prefix_li"
    time_impl "$name" "c" "$expected" "$out_c" "$prefix_c"
    processed=$((processed + 1))
done < "$MANIFEST"

if [ "$processed" -ne "$entry_count" ]; then
    echo "error: processed $processed entries, expected $entry_count" >&2
    exit 1
fi

python3 -B "$ROOT/bench_timer.py" report --results "$RESULTS_TSV" --out "$COMPARISON_TSV" --summary-out "$SUMMARY_TXT"

echo "METADATA $METADATA_TXT"
echo "RESULTS $RESULTS_TSV"
echo "RAW $RAW_DIR"
echo "COMPARISON $COMPARISON_TSV"
echo "SUMMARY $SUMMARY_TXT"
