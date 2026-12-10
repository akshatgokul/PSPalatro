# Build PSPalatro's EBOOT.PBP using the Docker PSPSDK toolchain.
# Usage: .\build.ps1   (from the repository root)

$ErrorActionPreference = "Stop"

if (-not (Get-Command docker -ErrorAction SilentlyContinue)) {
    Write-Error "docker is required (https://docs.docker.com/get-docker/)"
}

# Make sure the Docker engine is up (starts Docker Desktop on Windows if needed).
docker info *> $null
if ($LASTEXITCODE -ne 0 -and (Test-Path "C:\Program Files\Docker\Docker\Docker Desktop.exe")) {
    Write-Host "Starting Docker Desktop..."
    Start-Process "C:\Program Files\Docker\Docker\Docker Desktop.exe" | Out-Null
    foreach ($i in 1..60) {
        Start-Sleep -Seconds 2
        docker info *> $null
        if ($LASTEXITCODE -eq 0) { break }
    }
}

docker run --rm -v "${PWD}:/work" -w /work pspdev/pspdev:latest make
if ($LASTEXITCODE -eq 0) { Write-Host "Built EBOOT.PBP" }
