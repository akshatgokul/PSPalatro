#!/bin/sh
# Build and run everything: unit suites, gcov coverage, data audit.
cd "$(dirname "$0")/.." || exit 1
exec python tools/run_all.py "$@"
