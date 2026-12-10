# Build and run everything: unit suites, gcov coverage, data audit.
# Usage: .\tests\run_all.ps1
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
Push-Location $root
python tools\run_all.py @args
$code = $LASTEXITCODE
Pop-Location
exit $code
