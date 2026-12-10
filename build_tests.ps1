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
    "..\src\core\spectral.c",
    "..\src\core\jokers.c",
    "..\src\core\blinds.c",
    "..\src\core\vouchers.c",
    "..\src\core\tags.c",
    "..\src\core\decks.c",
    "..\src\core\stakes.c",
    "..\src\core\save.c",
    "..\src\core\audio_mix.c",
    "..\src\core\flow.c",
    "..\src\core\profile.c"
)
$tests = @(
    "test_main.c",
    "test_hands.c",
    "test_rng.c",
    "test_pricing.c",
    "test_save.c",
    "test_cashout.c",
    "test_scoring.c",
    "test_spectrals.c",
    "test_jokers.c",
    "test_blinds.c",
    "test_vouchers.c",
    "test_tags.c",
    "test_decks.c",
    "test_stakes.c",
    "test_audio.c",
    "test_flow.c"
)

& $gcc -Wall -Wextra -Wno-unused-parameter -O2 -std=c99 -I..\src -o tests_run.exe @core @tests -lm
if ($LASTEXITCODE -ne 0) { Write-Error "build failed"; Pop-Location; exit 1 }

& .\tests_run.exe
$code = $LASTEXITCODE
Pop-Location
exit $code
