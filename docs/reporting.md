# Reporting

## Non-Blocking Policy

SaferCpp keeps advisory scoring. A low score does not hard-fail the template, but the report still records `would_fail_gate` so a downstream repository can enforce stricter policy later without changing the evidence model.

## Stable Artifact Layout

The quality pipeline writes stable paths under `reports/`:

- `reports/latest/quality-report.json`
- `reports/latest/index.html`
- `reports/latest/operator-summary.md`
- `reports/latest/score-summary.png`
- `reports/latest/raw/`
- `reports/latest/runtime/`
- `reports/history/<commit-or-timestamp>/`
- `reports/mutation/summary.json` when mutation testing runs

Routine runs also retain:

- `reports/latest/raw/adversarial-evidence.json`
- `reports/latest/raw/fuzz-targets.json`
- `reports/latest/raw/oclint-complexity.xml`
- `reports/latest/runtime/telemetry.png`

## Evidence Rules

- Build, test, smoke, packaging, lint, and scan commands always retain stdout and stderr artifacts.
- Missing tools never produce synthetic success. The affected lane becomes `degraded` or `failed`, and the missing tool is surfaced in `tool_availability`.
- Structural scoring is limited to `src/` and public production headers with real logic.
- Tests, replay corpus files, fuzz harnesses, and benchmarks contribute evidence, but they do not inflate clean-code or hotspot scoring.
- JSON is the canonical machine-readable report. HTML mirrors the same lane content for operators.
- The complexity lane prefers OCLint PMD output when `oclint` is available, and records when it had to fall back.

## Routine Overall Formula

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

Mutation testing remains visible in `lanes`, but it does not contribute to the weighted routine `overall` score.

## Lane Formulas

### Buildability

```text
25% configure/build sanity
+ 25% app smoke
+ 20% repository metadata
+ 15% toolchain/C++20 target match
+ 15% packaging smoke
```

### Static Correctness

```text
60% linter/static-analysis issue score
+ 40% secondary analyzer score
```

### Dynamic Correctness

```text
70% CTest pass rate
+ 15% focused suite coverage
+ 15% replay corpus validation coverage
```

The focused routine suites are expected to cover:

- config parsing
- ingest edge cases
- diagnostics/runtime bundle behavior
- replay/regression inputs

### Adversarial Robustness

```text
25% adversarial pass rate
+ 25% replay/regression usefulness
+ 20% runtime line coverage under adversarial inputs
+ 15% runtime function coverage
+ 15% runtime branch/region coverage
```

This lane is meant to answer more than “did the smoke harness run?” The canonical report now surfaces:

- corpus file count
- replay case count and replay pass count
- generated case count
- executed case count
- reached production files when coverage is available
- observed input-category diversity and other usefulness signals

### Coverage

```text
50% runtime line coverage
+ 30% runtime function coverage
+ 20% runtime branch/region coverage
```

Coverage is intentionally scoped to `src/**` and production headers under `include/**`. Tests, tooling, and docs are not part of the headline coverage score.

### Complexity

```text
50% average runtime worst-function grade
+ 30% average runtime per-file function grade
+ 20% runtime files without severe hotspots
```

### Clean Code

```text
80% structural cleanliness
+ 20% static-analysis issue score
```

### Performance And Resource Budgets

```text
30% average latency budget
+ 25% p95 latency budget
+ 20% hot-path latency budget
+ 25% peak memory budget
```

### Security And Supply Chain

```text
60% dependency advisory score
+ 40% code security scan score
```

### Documentation And Explainability

```text
85% required-doc publication coverage
+ 15% API documentation coverage
```

### Operational Diagnosability

```text
30% diagnostics bundle
+ 25% structured logs
+ 20% machine-readable report
+ 15% subsystem timings
+ 10% stable artifact paths
```

### Mutation Testing

```text
Deep check only: killed mutants / total classified mutants
```

The mutation lane stays advisory and deep-only. It is populated when `reports/mutation/summary.json` exists.

## Lane Model

Every lane exposes:

- `formula`
- `status`
- `score`
- `grade`
- `summary`
- `findings`
- `notes`
- `artifacts`
- `would_fail_gate`

Hotspots remain visible in JSON under complexity metrics and findings. They are not HTML-only. Complexity metrics also record which evidence engine was used: `oclint`, `oclint+heuristic`, or `heuristic`.

Lane artifacts are named maps, not anonymous arrays, so downstream automation can link evidence without guessing file intent.

## Top-Level Report Model

The top-level JSON keeps these stable sections:

- `metadata`
- `overall`
- `quality_vector`
- `lanes`
- `operator_summary`
- `tool_availability`
- `known_gaps`
- `planned_deep_checks`
- `artifacts`

`operator_summary` is the decision-oriented surface. It captures:

- overall score, grade, and status
- weakest lanes
- top hotspots
- test counts
- adversarial/replay evidence counts
- degraded lanes
- known gaps
- planned deep checks

## Tool Availability And Degraded Lanes

`tool_availability` is the visible missing-tool section for operators. Each entry records:

- whether the tool was available
- whether it is expected in routine or only optional
- which lanes it impacts
- why the tool matters

This is how to interpret “degraded because tool missing” states without starting in raw stderr artifacts.

## Routine Vs Deep

Routine quality is the canonical happy path:

- `cmake --preset default`
- `cmake --build --preset default`
- `ctest --preset default`
- `./scripts/quality.sh --no-progress`
- `.\scripts\quality.ps1 -NoProgress`

Deep checks stay separate:

- mutation testing via `scripts/mutation.sh`
- ASan/UBSan via `cmake --preset asan-ubsan`
- ThreadSanitizer via `cmake --preset tsan`
- longer-running or coverage-guided adversarial campaigns
