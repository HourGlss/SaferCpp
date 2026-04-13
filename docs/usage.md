# Usage

## Linux Environment Bootstrap

For a Linux machine that does not already have the routine toolchain installed:

```bash
./init-linux.sh
eval "$(./init-linux.sh --print-env)"
```

That bootstrap path installs the routine-quality toolchain mirrored by CI:

- CMake and Ninja
- Clang, clang-tidy, clang-format, LLVM, and LLD
- Doxygen
- Git, curl, and CA certificates
- Go plus `osv-scanner`

Optional flags:

- `./init-linux.sh --deep`
- `./init-linux.sh --with-oclint`
- `./init-linux.sh --package-manager apt`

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

- `./init-linux.sh`
- `./scripts/install-oclint.sh`
- `.\scripts\install-oclint.ps1`

When `oclint` is on `PATH`, the complexity lane consumes `reports/latest/raw/oclint-complexity.xml`
before falling back to the built-in heuristic.

Routine report entrypoints for operators:

- `reports/latest/quality-report.json`
- `reports/latest/index.html`
- `reports/latest/operator-summary.md`
- `reports/latest/raw/adversarial-evidence.json`

## What The Sample Runtime Does

The sample application accepts a small JSON config, ingests deterministic message payloads,
records latency and memory observations, and emits a runtime diagnostics bundle under
`reports/latest/runtime/`.

Useful executable entrypoints after a build:

- `build/default/bin/saferc_cli`
- `build/default/bin/saferc_config_tests`
- `build/default/bin/saferc_ingest_tests`
- `build/default/bin/saferc_diagnostics_tests`
- `build/default/bin/saferc_replay_tests`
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

If a routine tool is missing, the report makes that explicit in both `tool_availability` and
`known_gaps` instead of leaving operators to infer it from raw stderr artifacts.
