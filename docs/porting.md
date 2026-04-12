# Porting

This repository is meant to be copied and adapted, not consumed as a finished application.

## Keep These Rules Intact

- Preserve one canonical quality entrypoint.
- Preserve stable artifact names under `reports/`.
- Preserve JSON and HTML reports that derive from the same underlying evidence.
- Keep structural scoring scoped to production code only.
- Keep hooks advisory by using `post-commit`, not `pre-commit`.
- Keep deep checks separate from routine local and CI runs.

## Expected Customization Points

- Replace the sample runtime under `src/` and `include/` with real domain logic.
- Tighten budgets in `config/performance-budgets.json`.
- Expand security policy in `config/dependency-policy.json`.
- Add real fuzz targets for untrusted parsing boundaries.
- Point the diagnostics bundle at real subsystem timings and trace data.

## C++20-Specific Recommendations

- Prefer Clang in at least one CI lane so coverage and sanitizer evidence remain first-class.
- Keep AddressSanitizer and UndefinedBehaviorSanitizer in deep workflows even if they are too
  expensive for every push.
- Treat ThreadSanitizer as opt-in for multithreaded downstream repositories.
- Keep mutation testing focused on high-value logic rather than every target.

