#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
REPO_ROOT="$SCRIPT_DIR"
SCRIPT_NAME=$(basename "$0")
OSV_SCANNER_VERSION="${OSV_SCANNER_VERSION:-v2.3.1}"

DRY_RUN=0
PRINT_ENV=0
DEEP_MODE=0
WITH_OCLINT=0
PACKAGE_MANAGER_OVERRIDE="${SAFERC_INIT_PACKAGE_MANAGER:-}"

usage() {
    cat <<EOF
Usage: ./$SCRIPT_NAME [options]

Bootstrap a Linux development environment for the canonical SaferCpp routine flow.

Options:
  --deep                    Also install optional deep-check helpers where practical.
  --with-oclint             Install OCLint via scripts/install-oclint.sh.
  --package-manager <name>  Force one of: apt, dnf, yum, pacman, zypper, apk.
  --print-env               Print the environment exports used by routine Linux CI.
  --dry-run                 Print the commands without executing them.
  -h, --help                Show this help text.

Examples:
  ./$SCRIPT_NAME
  ./$SCRIPT_NAME --deep
  eval "\$(./$SCRIPT_NAME --print-env)"
EOF
}

log() {
    printf '[init-linux] %s\n' "$*"
}

warn() {
    printf '[init-linux] warning: %s\n' "$*" >&2
}

die() {
    printf '[init-linux] error: %s\n' "$*" >&2
    exit 1
}

run() {
    if [[ "$DRY_RUN" -eq 1 ]]; then
        printf '+'
        for arg in "$@"; do
            printf ' %q' "$arg"
        done
        printf '\n'
        return 0
    fi

    "$@"
}

run_as_root() {
    if [[ "$EUID" -eq 0 ]]; then
        run "$@"
        return 0
    fi

    if command -v sudo >/dev/null 2>&1; then
        run sudo "$@"
        return 0
    fi

    die "Package installation requires root or sudo."
}

resolve_go_bin() {
    if [[ -n "${GOBIN:-}" ]]; then
        printf '%s\n' "$GOBIN"
        return 0
    fi

    if command -v go >/dev/null 2>&1; then
        local gopath
        gopath=$(go env GOPATH 2>/dev/null || true)
        if [[ -n "$gopath" ]]; then
            printf '%s/bin\n' "$gopath"
            return 0
        fi
    fi

    printf '%s/go/bin\n' "$HOME"
}

print_env_exports() {
    local go_bin
    go_bin=$(resolve_go_bin)
    printf 'export CC=clang\n'
    printf 'export CXX=clang++\n'
    printf 'export PATH=%q:$PATH\n' "$go_bin"
}

detect_package_manager() {
    if [[ -n "$PACKAGE_MANAGER_OVERRIDE" ]]; then
        printf '%s\n' "$PACKAGE_MANAGER_OVERRIDE"
        return 0
    fi

    if command -v apt-get >/dev/null 2>&1; then
        printf 'apt\n'
        return 0
    fi

    if command -v dnf >/dev/null 2>&1; then
        printf 'dnf\n'
        return 0
    fi

    if command -v yum >/dev/null 2>&1; then
        printf 'yum\n'
        return 0
    fi

    if command -v pacman >/dev/null 2>&1; then
        printf 'pacman\n'
        return 0
    fi

    if command -v zypper >/dev/null 2>&1; then
        printf 'zypper\n'
        return 0
    fi

    if command -v apk >/dev/null 2>&1; then
        printf 'apk\n'
        return 0
    fi

    die "Unable to detect a supported package manager. Install cmake, ninja, clang, llvm, doxygen, git, curl, and Go manually."
}

package_commands() {
    local manager="$1"

    case "$manager" in
        apt)
            UPDATE_CMD=(apt-get update)
            INSTALL_CMD=(
                apt-get install -y --no-install-recommends
                build-essential
                cmake
                ninja-build
                pkg-config
                clang
                clang-tidy
                clang-format
                llvm
                lld
                doxygen
                curl
                ca-certificates
                git
                golang-go
            )
            ;;
        dnf)
            UPDATE_CMD=(dnf makecache)
            INSTALL_CMD=(
                dnf install -y
                gcc-c++
                make
                cmake
                ninja-build
                pkgconf-pkg-config
                clang
                clang-tools-extra
                llvm
                lld
                doxygen
                curl
                ca-certificates
                git
                golang
            )
            ;;
        yum)
            UPDATE_CMD=(yum makecache)
            INSTALL_CMD=(
                yum install -y
                gcc-c++
                make
                cmake
                ninja-build
                pkgconfig
                clang
                clang-tools-extra
                llvm
                lld
                doxygen
                curl
                ca-certificates
                git
                golang
            )
            ;;
        pacman)
            UPDATE_CMD=(pacman -Sy --noconfirm)
            INSTALL_CMD=(
                pacman -S --noconfirm --needed
                base-devel
                cmake
                ninja
                pkgconf
                clang
                clang-tools-extra
                llvm
                lld
                doxygen
                curl
                ca-certificates
                git
                go
            )
            ;;
        zypper)
            UPDATE_CMD=(zypper --non-interactive refresh)
            INSTALL_CMD=(
                zypper --non-interactive install
                gcc-c++
                make
                cmake
                ninja
                pkg-config
                clang
                clang-tools
                llvm
                lld
                doxygen
                curl
                ca-certificates
                git
                go
            )
            ;;
        apk)
            UPDATE_CMD=(apk update)
            INSTALL_CMD=(
                apk add --no-cache
                build-base
                cmake
                ninja
                pkgconf
                clang
                clang-extra-tools
                llvm
                lld
                doxygen
                curl
                ca-certificates
                git
                go
            )
            ;;
        *)
            die "Unsupported package manager override: $manager"
            ;;
    esac
}

install_packages() {
    local manager="$1"
    package_commands "$manager"

    log "Installing routine Linux toolchain with $manager."
    run_as_root "${UPDATE_CMD[@]}"
    run_as_root "${INSTALL_CMD[@]}"
}

install_osv_scanner() {
    local go_bin
    go_bin=$(resolve_go_bin)

    if [[ "$DRY_RUN" -eq 0 ]] && ! command -v go >/dev/null 2>&1; then
        die "Go was not available after package installation; cannot install osv-scanner."
    fi

    log "Installing osv-scanner ${OSV_SCANNER_VERSION} into ${go_bin}."
    run mkdir -p "$go_bin"
    run env GOBIN="$go_bin" go install "github.com/google/osv-scanner/v2/cmd/osv-scanner@${OSV_SCANNER_VERSION}"

    if [[ "$DRY_RUN" -eq 0 ]]; then
        "$go_bin/osv-scanner" --version || warn "Installed osv-scanner, but version detection failed."
    fi
}

install_oclint() {
    log "Installing optional OCLint helper."
    run bash "$REPO_ROOT/scripts/install-oclint.sh"
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --deep)
            DEEP_MODE=1
            WITH_OCLINT=1
            ;;
        --with-oclint)
            WITH_OCLINT=1
            ;;
        --package-manager)
            shift
            [[ $# -gt 0 ]] || die "--package-manager requires a value."
            PACKAGE_MANAGER_OVERRIDE="$1"
            ;;
        --print-env)
            PRINT_ENV=1
            ;;
        --dry-run)
            DRY_RUN=1
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            die "Unknown option: $1"
            ;;
    esac
    shift
done

if [[ "$PRINT_ENV" -eq 1 ]]; then
    print_env_exports
    exit 0
fi

if [[ "$DRY_RUN" -eq 0 && "$(uname -s)" != "Linux" ]]; then
    die "This bootstrap script targets Linux systems."
fi

PACKAGE_MANAGER=$(detect_package_manager)
install_packages "$PACKAGE_MANAGER"
install_osv_scanner

if [[ "$WITH_OCLINT" -eq 1 ]]; then
    install_oclint
fi

cat <<EOF

Bootstrap completed.

Recommended shell exports for the canonical Linux path:
  eval "\$(./$SCRIPT_NAME --print-env)"

Canonical commands:
  cmake --preset default
  cmake --build --preset default
  ctest --preset default
  ./scripts/quality.sh --no-progress
EOF

if [[ "$DEEP_MODE" -eq 1 ]]; then
    cat <<'EOF'

Deep-check notes:
  - Sanitizer presets are covered by the Clang/LLVM toolchain installed above.
  - OCLint bootstrap was requested because deep quality uses it when available.
  - Mutation testing remains optional and still requires `mull-runner` on PATH.
EOF
fi
