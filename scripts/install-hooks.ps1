$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$sourceRoot = Split-Path -Parent $scriptDir

git -C $sourceRoot config core.hooksPath .githooks
Write-Output "Configured core.hooksPath to .githooks"

