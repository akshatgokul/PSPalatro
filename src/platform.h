// platform helpers (graphics.c, main.c). Kept out of global.h.
#pragma once

#include <stdbool.h>

#ifndef PSPALATRO_VERSION
#define PSPALATRO_VERSION "dev"   // the Makefile passes the real one
#endif

#define TEXCACHE_DIR "cache"

// One-line warning drawn on top of every frame for `frames` frames (0 clears). The text is copied.
void graphics_set_status_banner(const char *text, int frames);
