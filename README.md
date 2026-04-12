# SaferCpp

SaferCpp is a C++20 template that treats quality reporting as a first-class product surface.
The sample runtime is intentionally small. The repository exists to demonstrate a repeatable,
artifact-backed governance model with advisory scoring, stable evidence paths, and routine plus
deep checks.

## Quickstart

```powershell
cmake --preset default
cmake --build --preset default
ctest --preset default
.\scripts\quality.ps1 -NoProgress
```

```bash
cmake --preset default
cmake --build --preset default
ctest --preset default
./scripts/quality.sh --no-progress
```

## What The Template Produces

The canonical quality command writes:

- `reports/latest/quality-report.json`
- `reports/latest/index.html`
- `reports/latest/score-summary.png`
- `reports/latest/raw/`
- `reports/latest/runtime/`
- `reports/history/<commit-or-timestamp>/`

Optional deep workflows also retain:

- `reports/mutation/summary.json`

Routine reports also retain:

- `reports/latest/raw/fuzz-targets.json`
- `reports/latest/raw/oclint-complexity.xml`
- `reports/latest/runtime/telemetry.png`

## Governance Model

- One canonical report generator: `cmake -P scripts/quality.cmake`
- Wrapper entrypoints for PowerShell and POSIX shells
- Advisory scoring with `would_fail_gate` fields instead of local blocking
- Stable artifact names for machine and operator inspection
- Source-scoped structural scoring limited to `src/` and production headers
- Tests, fuzzing, and benchmarks treated as evidence, not scored source
- OCLint-backed complexity scoring when `oclint` is available, with the previous heuristic retained as fallback
- Non-blocking critical coverage thresholds and reached-file fuzz evidence in the JSON report
- Mutation testing surfaced as a deep lane when `reports/mutation/summary.json` exists
- Routine checks for fast feedback and deep checks for mutation, sanitizers, and extended fuzzing

Optional tool bootstrap helpers:

- `./scripts/install-oclint.sh`
- `.\scripts\install-oclint.ps1`

Operator guidance lives in [docs/usage.md](docs/usage.md), [docs/reporting.md](docs/reporting.md),
[docs/debug-handoff.md](docs/debug-handoff.md), and [docs/porting.md](docs/porting.md).
