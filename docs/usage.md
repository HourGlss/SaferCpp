# Usage

## Canonical Commands

Routine local flow:

```text
cmake --preset default
cmake --build --preset default
ctest --preset default
./scripts/quality.sh --no-progress
.\scripts\quality.ps1 -NoProgress
```

The wrappers both call the canonical generator:

```text
cmake -P scripts/quality.cmake
```

Optional complexity-tool bootstrap helpers:

- `./scripts/install-oclint.sh`
- `.\scripts\install-oclint.ps1`

When `oclint` is on `PATH`, the complexity lane consumes `reports/latest/raw/oclint-complexity.xml`
before falling back to the built-in heuristic.

## What The Sample Runtime Does

The sample application accepts a small JSON config, ingests deterministic message payloads,
records latency and memory observations, and emits a runtime diagnostics bundle under
`reports/latest/runtime/`.

Useful executable entrypoints after a build:

- `build/default/bin/saferc_cli`
- `build/default/bin/saferc_tests`
- `build/default/bin/saferc_adversarial_smoke`
- `build/default/bin/saferc_bench`
- `build/default/bin/quality_reporter`

## Deep Checks

Deep checks are intentionally separate from per-commit quality:

- `cmake --preset asan-ubsan && cmake --build --preset asan-ubsan`
- `cmake --preset tsan && cmake --build --preset tsan`
- `./scripts/mutation.sh`

The base template does not reject commits for weak scores. It records the evidence and marks
`would_fail_gate` so derived repositories can enforce stricter policy later.
