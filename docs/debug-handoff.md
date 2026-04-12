# Debug Handoff

When a downstream team needs to explain a failure later, the first stop is `reports/latest/raw/`.

Recommended handoff order:

1. Read `reports/latest/quality-report.json` for lane status, notes, and artifact links.
2. Inspect lane-specific raw stdout and stderr artifacts in `reports/latest/raw/`.
3. Open `reports/latest/runtime/diagnostics.json` and `reports/latest/runtime/application.log`
   for runtime evidence from the smoke executable.
4. Compare the latest run against `reports/history/<label>/` if regression timing matters.

## Common Cases

- Configure or build failures: inspect `cmake-configure-*` and `cmake-build-*`.
- Test regressions: inspect `ctest-*` and `ctest-junit.xml`.
- Fuzz regressions: inspect `fuzz-*` and retained corpora under `fuzz/corpus/`.
- Coverage issues: inspect `coverage.json`, `coverage-summary.txt`, and `coverage.xml`.
- Complexity issues: inspect `oclint-*` and `oclint-complexity.xml`.
- Security issues: inspect `osv-scanner.json` and `clang-tidy-security-*`.

The template intentionally retains degraded-tool notes so operators can distinguish "tool missing"
from "tool found problems".
