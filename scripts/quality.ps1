param(
    [switch]$NoProgress,
    [switch]$Deep,
    [string]$HistoryLabel = ""
)

$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$sourceRoot = Split-Path -Parent $scriptDir
$cmake = (Get-Command cmake -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty Source)
if (-not $cmake) {
    $candidate = "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
    if (Test-Path $candidate) {
        $cmake = $candidate
    } else {
        throw "cmake was not found on PATH and no Visual Studio bundled copy was discovered."
    }
}

$arguments = @("-DQUALITY_SOURCE_ROOT=$sourceRoot")
if ($NoProgress) {
    $arguments += "-DQUALITY_NO_PROGRESS=ON"
}
if ($Deep) {
    $arguments += "-DQUALITY_DEEP_MODE=ON"
}
if ($HistoryLabel) {
    $arguments += "-DQUALITY_HISTORY_LABEL=$HistoryLabel"
}
$arguments += "-P"
$arguments += (Join-Path $scriptDir "quality.cmake")

& $cmake @arguments
exit $LASTEXITCODE
