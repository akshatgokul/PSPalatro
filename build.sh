#!/bin/sh
# Build PSPalatro's EBOOT.PBP using the Docker PSPSDK toolchain.
# Usage: ./build.sh            (from the repository root)
set -e

if ! command -v docker >/dev/null 2>&1; then
    echo "error: docker is required (https://docs.docker.com/get-docker/)" >&2
    exit 1
fi

docker run --rm -v "$(pwd):/work" -w /work pspdev/pspdev:latest make
echo "Built EBOOT.PBP"
