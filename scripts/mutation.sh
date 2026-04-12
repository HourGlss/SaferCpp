#!/usr/bin/env sh
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
SOURCE_ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
OUTPUT_DIR="$SOURCE_ROOT/reports/mutation"
SUMMARY_JSON="$OUTPUT_DIR/summary.json"

mkdir -p "$OUTPUT_DIR"

if ! command -v mull-runner >/dev/null 2>&1; then
  cat >"$SUMMARY_JSON" <<'EOF'
{
  "completed": false,
  "status": "degraded",
  "summary": "mull-runner was not available; mutation testing did not run.",
  "mutation_score": null,
  "counts": {
    "killed": 0,
    "survived": 0,
    "suspicious": 0,
    "timeout": 0
  },
  "notes": [
    "Install Mull on Linux or WSL to activate mutation testing."
  ],
  "artifacts": {}
}
EOF
  exit 0
fi

cmake --preset default >/dev/null
cmake --build --preset default >/dev/null

TEST_BINARY="$SOURCE_ROOT/build/default/bin/saferc_tests"
if [ ! -x "$TEST_BINARY" ] && [ -x "$SOURCE_ROOT/build/default/bin/saferc_tests.exe" ]; then
  TEST_BINARY="$SOURCE_ROOT/build/default/bin/saferc_tests.exe"
fi

if [ ! -x "$TEST_BINARY" ]; then
  cat >"$SUMMARY_JSON" <<'EOF'
{
  "completed": false,
  "status": "failed",
  "summary": "The saferc_tests binary was missing after the build.",
  "mutation_score": null,
  "counts": {
    "killed": 0,
    "survived": 0,
    "suspicious": 0,
    "timeout": 0
  },
  "notes": [
    "Build the default preset before running mutation testing."
  ],
  "artifacts": {}
}
EOF
  exit 0
fi

MULL_STDOUT="$OUTPUT_DIR/mull-stdout.txt"
MULL_STDERR="$OUTPUT_DIR/mull-stderr.txt"

mull-runner "$TEST_BINARY" --allow-surviving --reporters Elements --report-dir "$OUTPUT_DIR" --report-name mull-report \
  >"$MULL_STDOUT" 2>"$MULL_STDERR" || true

SURVIVED=$(grep -Eo 'survived:[[:space:]]*[0-9]+' "$MULL_STDOUT" "$MULL_STDERR" 2>/dev/null | tail -n1 | grep -Eo '[0-9]+' || printf '0')
KILLED=$(grep -Eo 'killed:[[:space:]]*[0-9]+' "$MULL_STDOUT" "$MULL_STDERR" 2>/dev/null | tail -n1 | grep -Eo '[0-9]+' || printf '0')
SUSPICIOUS=$(grep -Eo 'suspicious:[[:space:]]*[0-9]+' "$MULL_STDOUT" "$MULL_STDERR" 2>/dev/null | tail -n1 | grep -Eo '[0-9]+' || printf '0')
TIMEOUTS=$(grep -Eo 'timeout:[[:space:]]*[0-9]+' "$MULL_STDOUT" "$MULL_STDERR" 2>/dev/null | tail -n1 | grep -Eo '[0-9]+' || printf '0')
TOTAL=$((SURVIVED + KILLED + SUSPICIOUS + TIMEOUTS))
SCORE=0.0
if [ "$TOTAL" -gt 0 ]; then
  SCORE=$(awk "BEGIN { printf \"%.2f\", ($KILLED / $TOTAL) * 100 }")
fi

cat >"$SUMMARY_JSON" <<EOF
{
  "completed": true,
  "status": "completed",
  "summary": "Mutation testing ran against saferc_tests.",
  "mutation_score": $SCORE,
  "counts": {
    "killed": $KILLED,
    "survived": $SURVIVED,
    "suspicious": $SUSPICIOUS,
    "timeout": $TIMEOUTS
  },
  "notes": [
    "Mutation testing is a deep check and remains advisory in the base template."
  ],
  "artifacts": {
    "run_stdout": "mull-stdout.txt",
    "run_stderr": "mull-stderr.txt",
    "report_dir": "mull-report"
  }
}
EOF
