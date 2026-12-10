#!/bin/sh
# reproducible build check: two clean Docker builds must give one EBOOT.PBP sha256.
# Usage (repo root, Git Bash): sh scripts/build_hash.sh   -> writes EBOOT.PBP.sha256
set -e
cd "$(dirname "$0")/.."
MSYS_NO_PATHCONV=1 docker run --rm -v "$(pwd -W 2>/dev/null || pwd):/work" -w /work pspdev/pspdev:latest sh -c '
  make clean >/dev/null; make >/dev/null 2>&1 || { echo build failed; exit 1; }; a=$(sha256sum EBOOT.PBP | cut -d" " -f1)
  make clean >/dev/null; make >/dev/null 2>&1 || { echo build failed; exit 1; }; b=$(sha256sum EBOOT.PBP | cut -d" " -f1)
  echo "build 1: $a"; echo "build 2: $b"
  [ "$a" = "$b" ] || { echo "NOT reproducible"; exit 1; }
  echo "$a  EBOOT.PBP" > EBOOT.PBP.sha256; echo reproducible'
