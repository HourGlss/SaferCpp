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
./init-linux.sh
eval "$(./init-linux.sh --print-env)"
cmake --preset default
cmake --build --preset default
ctest --preset default
./scripts/quality.sh --no-progress
```

## What The Template Produces

The canonical quality command writes:

- `reports/latest/quality-report.json`
- `reports/latest/index.html`
- `reports/latest/operator-summary.md`
- `reports/latest/score-summary.png`
- `reports/latest/raw/`
- `reports/latest/runtime/`
- `reports/history/<commit-or-timestamp>/`

Optional deep workflows also retain:

- `reports/mutation/summary.json`

Routine reports also retain:

- `reports/latest/raw/adversarial-evidence.json`
- `reports/latest/raw/fuzz-targets.json`
- `reports/latest/raw/oclint-complexity.xml`
- `reports/latest/runtime/telemetry.png`

## Governance Model

- One canonical report generator: `cmake -P scripts/quality.cmake`
- Wrapper entrypoints for PowerShell and POSIX shells
- Advisory scoring with `would_fail_gate` fields instead of local blocking
- Stable artifact names for machine and operator inspection
- Source-scoped structural scoring limited to `src/` and production headers
- Tests, replay corpus files, fuzzing, and benchmarks treated as evidence, not scored source
- OCLint-backed complexity scoring when `oclint` is available, with the heuristic retained as fallback
- Non-blocking critical coverage thresholds and reached-file adversarial evidence in the JSON report
- Mutation testing surfaced as a deep lane when `reports/mutation/summary.json` exists
- Routine checks for fast feedback and deep checks for mutation, sanitizers, and extended fuzzing

## Quality Model

Routine quality stays advisory. The report always records `would_fail_gate`, but the base template does not convert low scores into hard local failures.

The routine overall score is:

```text
12% buildability
+ 14% static correctness
+ 14% dynamic correctness
+ 10% adversarial robustness
+ 14% coverage
+ 12% complexity
+ 12% clean code
+ 10% performance
+ 10% security and supply chain
+ 5% documentation and explainability
+ 5% operational diagnosability
```

The routine lane formulas are explicit:

- Buildability: `25% configure/build sanity + 25% app smoke + 20% repository metadata + 15% toolchain/C++20 target match + 15% packaging smoke`
- Static correctness: `60% linter/static-analysis issue score + 40% secondary analyzer score`
- Dynamic correctness: `70% CTest pass rate + 15% focused suite coverage + 15% replay corpus validation coverage`
- Adversarial robustness: `25% adversarial pass rate + 25% replay/regression usefulness + 20% runtime line coverage under adversarial inputs + 15% runtime function coverage + 15% runtime branch/region coverage`
- Coverage: `50% runtime line coverage + 30% runtime function coverage + 20% runtime branch/region coverage`
- Complexity: `50% average worst-function grade + 30% average per-file function grade + 20% files without severe hotspots`
- Clean code: `80% structural cleanliness + 20% static-analysis issue score`
- Performance and resource budgets: `30% average latency budget + 25% p95 latency budget + 20% hot-path latency budget + 25% peak memory budget`
- Security and supply chain: `60% dependency advisory score + 40% code security scan score`
- Documentation and explainability: `85% required-doc publication coverage + 15% API documentation coverage`
- Operational diagnosability: `30% diagnostics bundle + 25% structured logs + 20% machine-readable report + 15% subsystem timings + 10% stable artifact paths`
- Mutation testing: deep-only informational lane populated from `reports/mutation/summary.json`

## Operator Surfaces

Operators should not need to read the source to understand a run:

- `reports/latest/quality-report.json` is the canonical machine-readable report.
- `reports/latest/index.html` mirrors the same lane content for humans.
- `reports/latest/operator-summary.md` is the GitHub-friendly operator summary.
- `reports/latest/raw/adversarial-evidence.json` records replay counts, corpus counts, and reached-file evidence when available.
- `tool_availability` and `known_gaps` make missing-tool and degraded-lane states explicit.

Optional tool bootstrap helpers:

- `./init-linux.sh`
- `./scripts/install-oclint.sh`
- `.\scripts\install-oclint.ps1`

Operator guidance lives in [docs/usage.md](docs/usage.md), [docs/reporting.md](docs/reporting.md),
[docs/debug-handoff.md](docs/debug-handoff.md), and [docs/porting.md](docs/porting.md).
