# Build and run the host test suite (src/core only) with MinGW gcc.
# Usage: .\build_tests.ps1

$ErrorActionPreference = "Stop"

$gcc = "C:\MinGW\bin\gcc.exe"
if (-not (Test-Path $gcc)) { $gcc = "gcc" }   # fall back to PATH

$root = Split-Path -Parent $MyInvocation.MyCommand.Path
Push-Location (Join-Path $root "tests")

$core = @(
    "..\src\core\rng.c",
    "..\src\core\hands.c",
    "..\src\core\format.c",
    "..\src\core\shop.c",
    "..\src\core\cashout.c",
    "..\src\core\scoring.c",
    "..\src\core\save.c"
)
$tests = @(
    "test_main.c",
    "test_hands.c",
    "test_rng.c",
    "test_pricing.c",
    "test_save.c",
    "test_cashout.c",
    "test_scoring.c"
)

& $gcc -Wall -Wextra -Wno-unused-parameter -O2 -std=c99 -I..\src -o tests_run.exe @core @tests -lm
if ($LASTEXITCODE -ne 0) { Write-Error "build failed"; Pop-Location; exit 1 }

& .\tests_run.exe
$code = $LASTEXITCODE
Pop-Location
exit $code
