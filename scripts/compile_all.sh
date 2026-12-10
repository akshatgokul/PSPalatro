#!/bin/sh
# Compile every translation unit separately to surface all errors/warnings.
# Usage: docker run --rm -v "${PWD}:/work" -w /work pspdev/pspdev:latest scripts/compile_all.sh
CFLAGS="-I. -I/usr/local/pspdev/psp/include -I/usr/local/pspdev/psp/sdk/include -Wall -Wextra -Wno-unused-label -G0 -Ofast -D_PSP_FW_VERSION=600"

for f in src/main.c src/callbacks.c src/archive.c src/ini.c src/audio.c src/graphics.c src/input.c src/draw.c src/game_util.c src/entity_event.c src/automated_events.c src/game_input.c src/game.c; do
    echo "=== $f"
    psp-gcc $CFLAGS -c "$f" -o /tmp/t.o 2>&1 | grep -E "error:|warning:" | sort | uniq -c | sort -rn | head -20
    rm -f /tmp/t.o
done
