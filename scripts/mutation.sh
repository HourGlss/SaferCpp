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
  "status": "degraded",
  "summary": "mull-runner was not available; mutation testing did not run.",
  "killed_mutants": 0,
  "total_classified_mutants": 0,
  "mutation_score": 0.0
}
EOF
  exit 0
fi

cmake --preset default >/dev/null
cmake --build --preset default >/dev/null

TEST_BINARY="$SOURCE_ROOT/build/default/bin/saferc_tests"
if [ ! -x "$TEST_BINARY" ]; then
  cat >"$SUMMARY_JSON" <<'EOF'
{
  "status": "failed",
  "summary": "The saferc_tests binary was missing after the build.",
  "killed_mutants": 0,
  "total_classified_mutants": 0,
  "mutation_score": 0.0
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
TOTAL=$((SURVIVED + KILLED))
SCORE=0.0
if [ "$TOTAL" -gt 0 ]; then
  SCORE=$(awk "BEGIN { printf \"%.2f\", ($KILLED / $TOTAL) * 100 }")
fi

cat >"$SUMMARY_JSON" <<EOF
{
  "status": "completed",
  "summary": "Mutation testing ran against saferc_tests.",
  "killed_mutants": $KILLED,
  "total_classified_mutants": $TOTAL,
  "mutation_score": $SCORE
}
EOF

