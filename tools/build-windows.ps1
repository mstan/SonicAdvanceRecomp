# Run from PowerShell; all build options are forwarded as distinct arguments.
$ErrorActionPreference = 'Stop'
& py -3 (Join-Path $PSScriptRoot 'build.py') @args
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
