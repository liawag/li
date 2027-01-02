#!/bin/sh
# 中文：li Linux 一键安装脚本：按当前架构下载 GitHub Release 并仅安装到用户家目录。
# English: li Linux one-click installer: download a GitHub Release for the current architecture and install only into the user's home directory.
set -eu

# 中文：仓库与默认安装根目录（始终位于用户家目录内，除非用户显式覆盖 LI_INSTALL_DIR）。
# English: Repository and default install root (always inside the user's home unless LI_INSTALL_DIR is explicitly set).
REPO=${LI_REPO:-liawag/li}
VERSION=${LI_VERSION:-latest}
INSTALL_ROOT=${LI_INSTALL_DIR:-"$HOME/.li"}
RELEASE_BASE=${LI_RELEASE_BASE:-"https://github.com/${REPO}/releases/download"}

# 中文：打印帮助信息。
# English: Print help text.
usage() {
    cat <<'EOF'
Usage: install.sh [--version <tag|semver>] [--help]
  --version  Semantic version (0.2.0, 1.0.0) or tag (v0.2.0, v1.0.0); default: latest.
  --help     Show this help.
Environment:
  LI_VERSION        Same as --version.
  LI_INSTALL_DIR    Installation root; default: $HOME/.li.
  LI_RELEASE_BASE   Override release download base URL.
This installer never uses sudo and installs only under the user's home directory.
EOF
}

while [ $# -gt 0 ]; do
    case "$1" in
        --version)
            [ $# -ge 2 ] || { echo "error: --version requires a value" >&2; exit 1; }
            VERSION=$2
            shift 2
            ;;
        --version=*)
            VERSION=${1#--version=}
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "error: unknown argument: $1" >&2
            usage >&2
            exit 1
            ;;
    esac
done

# 中文：将语义版本（如 0.2.0）映射为语义版本标签形式（v0.2.0）。
# English: Map a semantic version (such as 0.2.0) to its tag form (v0.2.0).
normalize_tag() {
    input=$1
    case "$input" in
        v*) echo "$input" ;;
        [0-9]*.[0-9]*.[0-9]*) echo "v$input" ;;
        *) echo "$input" ;;
    esac
}

# 中文：检测操作系统与 CPU 架构，并映射为发行资产平台名。
# English: Detect OS and CPU architecture and map them to release asset platform names.
platform_name() {
    os=$(uname -s)
    machine=$(uname -m)
    case "$os" in
        Linux)
            case "$machine" in
                x86_64|amd64) echo "linux-x86_64" ;;
                aarch64|arm64) echo "linux-aarch64" ;;
                armv7l|armv7|armv8l) echo "linux-armv7" ;;
                armv6l|armv6|armel) echo "linux-armel" ;;
                arm) echo "linux-armv7" ;;
                i386|i486|i586|i686) echo "linux-i686" ;;
                riscv64) echo "linux-riscv64" ;;
                ppc64le|powerpc64le) echo "linux-ppc64le" ;;
                ppc64|powerpc64) echo "linux-ppc64" ;;
                powerpc|ppc) echo "linux-ppc" ;;
                s390x) echo "linux-s390x" ;;
                loongarch64) echo "linux-loongarch64" ;;
                sparc64) echo "linux-sparc64" ;;
                *)
                    echo "error: unsupported Linux architecture: $machine" >&2
                    exit 1
                    ;;
            esac
            ;;
        Darwin)
            case "$machine" in
                x86_64) echo "macos-x86_64" ;;
                arm64) echo "macos-arm64" ;;
                *)
                    echo "error: unsupported macOS architecture: $machine" >&2
                    exit 1
                    ;;
            esac
            ;;
        *)
            echo "error: unsupported operating system: $os (Linux/macOS only; use install.ps1 on Windows)" >&2
            exit 1
            ;;
    esac
}

command -v curl >/dev/null 2>&1 || { echo "error: curl is required" >&2; exit 1; }
command -v tar >/dev/null 2>&1 || { echo "error: tar is required" >&2; exit 1; }

# 中文：确定版本标签；latest 通过 GitHub Releases 重定向解析。
# English: Resolve the version tag; latest is resolved through the GitHub Releases redirect.
if [ "$VERSION" = "latest" ]; then
    if [ -n "${LI_LATEST_TAG:-}" ]; then
        TAG=$LI_LATEST_TAG
    else
        latest_url=$(curl -fsSL -o /dev/null -w '%{url_effective}' "https://github.com/${REPO}/releases/latest")
        TAG=${latest_url##*/}
        [ -n "$TAG" ] && [ "$TAG" != "latest" ] || { echo "error: could not resolve latest release" >&2; exit 1; }
    fi
else
    TAG=$(normalize_tag "$VERSION")
fi

PLATFORM=$(platform_name)
ASSET="li-${TAG}-${PLATFORM}.tar.gz"
TMP_DIR=$(mktemp -d)
trap 'rm -rf "$TMP_DIR"' EXIT INT TERM

# 中文：下载发行包与校验和文件。
# English: Download the release archive and checksum file.
echo "Downloading ${ASSET} (${TAG})..."
curl -fsSL "${RELEASE_BASE}/${TAG}/${ASSET}" -o "${TMP_DIR}/${ASSET}"
curl -fsSL "${RELEASE_BASE}/${TAG}/SHA256SUMS" -o "${TMP_DIR}/SHA256SUMS"

# 中文：校验下载归档的 SHA-256。
# English: Verify the SHA-256 of the downloaded archive.
expected=$(awk -v file="$ASSET" '$2 == file { print $1; exit }' "${TMP_DIR}/SHA256SUMS")
[ -n "$expected" ] || { echo "error: ${ASSET} is missing from SHA256SUMS" >&2; exit 1; }
if command -v sha256sum >/dev/null 2>&1; then
    actual=$(sha256sum "${TMP_DIR}/${ASSET}" | awk '{ print $1 }')
elif command -v shasum >/dev/null 2>&1; then
    actual=$(shasum -a 256 "${TMP_DIR}/${ASSET}" | awk '{ print $1 }')
else
    echo "error: sha256sum or shasum is required for checksum verification" >&2
    exit 1
fi
[ "$expected" = "$actual" ] || { echo "error: SHA-256 mismatch for ${ASSET}" >&2; exit 1; }

# 中文：解压并安装到用户家目录下的版本目录，再更新 current 与 bin 链接。
# English: Extract into a versioned directory under the user's home and update current/bin links.
# 中文：归档内含 bin/li 与打包依赖 lib/（如 libc.so.6）；二进制 RUNPATH 为 $ORIGIN/../lib，因此通过 current 符号链接运行即可自动找到包内依赖，安装脚本无需额外处理。
# English: The archive contains bin/li plus bundled lib/ dependencies (such as libc.so.6); the binary's RUNPATH is $ORIGIN/../lib, so running through the current symlink resolves the bundled libraries automatically and the installer needs no extra handling.
EXTRACT_DIR="${TMP_DIR}/extract"
mkdir -p "$EXTRACT_DIR"
tar -xzf "${TMP_DIR}/${ASSET}" -C "$EXTRACT_DIR"
[ -x "${EXTRACT_DIR}/bin/li" ] || { echo "error: archive does not contain bin/li" >&2; exit 1; }

VERSION_DIR="${INSTALL_ROOT}/versions/${TAG}"
mkdir -p "${INSTALL_ROOT}/versions" "${INSTALL_ROOT}/bin"
rm -rf "$VERSION_DIR"
mkdir -p "$VERSION_DIR"
cp -R "${EXTRACT_DIR}/." "$VERSION_DIR/"
rm -f "${INSTALL_ROOT}/current"
ln -s "versions/${TAG}" "${INSTALL_ROOT}/current"
rm -f "${INSTALL_ROOT}/bin/li"
ln -s "../current/bin/li" "${INSTALL_ROOT}/bin/li"
# 中文：若归档包含独立工具，同样创建用户家目录下的启动链接。
# English: If the archive ships standalone tools, create launcher symlinks for them under the user's home as well.
for tool in li-fmt li-lint li-doc li-lsp li-dap; do
    if [ -f "${VERSION_DIR}/bin/${tool}" ]; then
        rm -f "${INSTALL_ROOT}/bin/${tool}"
        ln -s "../current/bin/${tool}" "${INSTALL_ROOT}/bin/${tool}"
    fi
done

# 中文：仅在用户自己的 shell 配置文件中补充 PATH，不修改系统全局配置。
# English: Add PATH only to the user's own shell profile, without touching global system configuration.
case "${SHELL:-}" in
    *zsh) rc_file="$HOME/.zshrc" ;;
    *bash) rc_file="$HOME/.bashrc" ;;
    *) rc_file="$HOME/.profile" ;;
esac
if [ ! -f "$rc_file" ] || ! grep -Fq "# li installer PATH" "$rc_file"; then
    printf '\n# li installer PATH\nexport PATH="%s/bin:$PATH"\n' "$INSTALL_ROOT" >> "$rc_file"
    echo "Added ${INSTALL_ROOT}/bin to PATH in ${rc_file}; restart your shell or run: export PATH=\"${INSTALL_ROOT}/bin:\$PATH\""
fi

echo "Installed li ${TAG} for ${PLATFORM} under ${VERSION_DIR}"
"${INSTALL_ROOT}/bin/li" --version
