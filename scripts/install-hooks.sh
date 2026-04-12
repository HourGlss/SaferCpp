#!/usr/bin/env sh
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
SOURCE_ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)

git -C "$SOURCE_ROOT" config core.hooksPath .githooks
printf 'Configured core.hooksPath to .githooks\n'

