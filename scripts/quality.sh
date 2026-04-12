#!/usr/bin/env sh
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
SOURCE_ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)

NO_PROGRESS=OFF
DEEP_MODE=OFF
HISTORY_LABEL=

for arg in "$@"; do
  case "$arg" in
    --no-progress)
      NO_PROGRESS=ON
      ;;
    --deep)
      DEEP_MODE=ON
      ;;
    --history-label=*)
      HISTORY_LABEL=${arg#*=}
      ;;
  esac
done

set -- "-DQUALITY_SOURCE_ROOT=$SOURCE_ROOT"
[ "$NO_PROGRESS" = "ON" ] && set -- "$@" "-DQUALITY_NO_PROGRESS=ON"
[ "$DEEP_MODE" = "ON" ] && set -- "$@" "-DQUALITY_DEEP_MODE=ON"
[ -n "$HISTORY_LABEL" ] && set -- "$@" "-DQUALITY_HISTORY_LABEL=$HISTORY_LABEL"

cmake "$@" -P "$SCRIPT_DIR/quality.cmake"
