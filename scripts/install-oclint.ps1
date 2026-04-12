$oclint = Get-Command oclint -ErrorAction SilentlyContinue
if ($oclint) {
    & $oclint.Source -version
    exit $LASTEXITCODE
}

$brew = Get-Command brew -ErrorAction SilentlyContinue
if ($brew) {
    brew tap oclint/formulae
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }
    brew install oclint
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }
    oclint -version
    exit $LASTEXITCODE
}

Write-Error @'
Unable to install OCLint automatically on this machine.

The quality pipeline will fall back to the built-in heuristic unless `oclint` is on PATH.
Upstream Windows support remains experimental, and upstream GitHub releases currently do not
publish binary assets. Official references:

- https://docs.oclint.org/en/stable/guide/cmake.html
- https://docs.oclint.org/en/stable/intro/overview.html
'@
exit 1
