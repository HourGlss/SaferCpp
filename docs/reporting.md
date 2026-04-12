# Reporting

## Stable Artifact Layout

The quality pipeline writes stable paths under `reports/`:

- `reports/latest/quality-report.json`
- `reports/latest/index.html`
- `reports/latest/score-summary.png`
- `reports/latest/raw/`
- `reports/latest/runtime/`
- `reports/history/<commit-or-timestamp>/`
- `reports/mutation/summary.json` when mutation testing runs

Routine runs also retain target-level and runtime diagnostics evidence:

- `reports/latest/raw/fuzz-targets.json`
- `reports/latest/raw/oclint-complexity.xml`
- `reports/latest/runtime/telemetry.png`

## Evidence Rules

- Build, test, smoke, packaging, lint, and scan commands always retain stdout and stderr artifacts.
- Missing tools never produce synthetic success. The lane becomes `degraded` or `failed`.
- Structural scoring is limited to `src/` and public production headers with real logic.
- Tests, fuzzing, and benchmarks contribute evidence but are excluded from cleanliness and hotspot scoring.
- JSON is the canonical machine-readable report; HTML mirrors the same lane content for operators.
- The complexity lane prefers OCLint PMD output when `oclint` is available, and records when it had to fall back.

## Lane Model

Each lane records:

- `slug`
- `title`
- `status`
- `score`
- `grade`
- `formula`
- `summary`
- `would_fail_gate`
- `metrics`
- `findings`
- `notes`
- `artifacts`

Hotspots remain visible in JSON under complexity metrics and findings. They are not HTML-only.
Complexity metrics also record which evidence engine was used: `oclint`, `oclint+heuristic`, or `heuristic`.

Lane artifacts are named maps, not anonymous arrays, so downstream automation can link evidence
without guessing file intent.

## Report Model

The top-level JSON keeps these stable sections:

- `metadata`
- `overall`
- `quality_vector`
- `lanes`
- `known_gaps`
- `planned_deep_checks`
- `artifacts`

`quality_vector` is a named dimension map rather than a lane list. Mutation testing is retained as a
deep lane in `lanes`, but it does not contribute to the weighted routine `overall` score.

## Coverage And Adversarial Evidence

- Coverage metrics stay scoped to production files under `src/` and production headers under `include/`.
- The coverage lane retains per-file entries and non-blocking critical-file thresholds for core runtime modules.
- The adversarial lane records fuzz target metadata and reached production files when coverage artifacts exist.
- Missing coverage tooling degrades the lane honestly; it does not fake reached files or thresholds.
