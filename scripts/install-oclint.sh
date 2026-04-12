#!/usr/bin/env bash
set -euo pipefail

if command -v oclint >/dev/null 2>&1; then
    oclint -version
    exit 0
fi

ensure_brew() {
    if command -v brew >/dev/null 2>&1; then
        return 0
    fi

    if [[ "$(uname -s)" == "Linux" ]]; then
        NONINTERACTIVE=1 /bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"
        if [[ -x /home/linuxbrew/.linuxbrew/bin/brew ]]; then
            eval "$(/home/linuxbrew/.linuxbrew/bin/brew shellenv)"
            return 0
        fi
    fi

    return 1
}

if ensure_brew; then
    brew tap oclint/formulae
    brew install oclint
    oclint -version
    exit 0
fi

cat >&2 <<'EOF'
Unable to install OCLint automatically on this machine.

The quality pipeline will fall back to the built-in heuristic unless `oclint` is on PATH.
Upstream Windows support remains experimental, and upstream GitHub releases currently do not
publish binary assets. Official references:

- https://docs.oclint.org/en/stable/guide/cmake.html
- https://docs.oclint.org/en/stable/intro/overview.html
EOF
exit 1
