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

## Evidence Rules

- Build, test, smoke, packaging, lint, and scan commands always retain stdout and stderr artifacts.
- Missing tools never produce synthetic success. The lane becomes `degraded` or `failed`.
- Structural scoring is limited to `src/` and public production headers with real logic.
- Tests, fuzzing, and benchmarks contribute evidence but are excluded from cleanliness and hotspot scoring.
- JSON is the canonical machine-readable report; HTML mirrors the same lane content for operators.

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

