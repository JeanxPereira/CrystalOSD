[CmdletBinding()]
param([string]$Preset = 'tests-debug')

$ErrorActionPreference = 'Stop'
$buildScript = Join-Path $PSScriptRoot 'build.ps1'
if (-not (Test-Path (Join-Path (Split-Path $PSScriptRoot) 'build/tests/CMakeCache.txt'))) { & $buildScript configure tests; if ($LASTEXITCODE -ne 0) { exit 1 } }
& $buildScript build $Preset
if ($LASTEXITCODE -ne 0) { exit 1 }
& $buildScript test $Preset
exit $LASTEXITCODE
