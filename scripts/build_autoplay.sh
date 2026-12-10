#!/bin/sh
# Build a test EBOOT with AUTOPLAY (scripted input) and DEBUG (FPS overlay) from a scratch
# copy of the tree, so the normal build output stays untouched.
# Usage: sh scripts/build_autoplay.sh [source_dir]   -> writes <source_dir>/out/EBOOT_autoplay.PBP
# TEST_FLAGS / TEST_NAME select another test build (scripts/build_autotest.sh).
set -e
SRC="${1:-$(cd "$(dirname "$0")/.." && pwd)}"
TEST_FLAGS="${TEST_FLAGS:-AUTOPLAY=1}"
TEST_NAME="${TEST_NAME:-autoplay}"
SCRATCH="${TMPDIR:-/tmp}/pspalatro_${TEST_NAME}_build"
rm -rf "$SCRATCH"
mkdir -p "$SCRATCH"
(cd "$SRC" && tar cf - --exclude=out --exclude=.git --exclude='*.o' --exclude='*.elf' --exclude='*.PBP' --exclude='*.SFO' .) | (cd "$SCRATCH" && tar xf -)
for i in $(seq 1 30); do
    MSYS_NO_PATHCONV=1 docker run --rm -v "$(cd "$SCRATCH" && pwd -W):/work" -w /work pspdev/pspdev:latest sh -c "make clean >/dev/null; make DEBUG=1 $TEST_FLAGS 2>&1 | grep -E -A3 'warning|error' || true; ls -la EBOOT.PBP" && break
    rc=$?
    [ $rc -ne 125 ] && exit $rc
    sleep 10
done
mkdir -p "$SRC/out"
cp "$SCRATCH/EBOOT.PBP" "$SRC/out/EBOOT_$TEST_NAME.PBP"
echo "wrote $SRC/out/EBOOT_$TEST_NAME.PBP"
