#!/bin/sh
# Build the in-engine self-test EBOOT (make DEBUG=1 AUTOTEST=1, scratch copy).
# Usage: sh scripts/build_autotest.sh [source_dir]   -> writes <source_dir>/out/EBOOT_autotest.PBP
export TEST_FLAGS="AUTOTEST=1" TEST_NAME="autotest"
exec sh "$(dirname "$0")/build_autoplay.sh" "$@"
