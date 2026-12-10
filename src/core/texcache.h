// Derived texture cache (): the decoded RGBA of one archive PNG, stored on the Memory Stick so
// later boots skip zip inflate + PNG decode. Keyed by the archive entry's CRC-32 and size, so a
// different Balatro.exe (any changed asset) misses and rebuilds that file. Plain stdio, host-testable.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TEXCACHE_MAX_DIM 4096

// "dir/resources_textures_1x_Jokers.png.ptc" ('/' in the entry name becomes '_').
void texcache_path(char *out, size_t out_size, const char *dir, const char *entry);

// malloc'd w*h*4 RGBA (free() it), or NULL on miss, stale key, truncation or checksum mismatch.
uint8_t *texcache_read(const char *path, uint32_t src_crc, uint32_t src_size, int *w, int *h);

// Writes path.tmp then renames it over path. False (and no file left behind) when the
// stick is full, locked or gone; the caller just keeps the freshly decoded image.
bool texcache_write(const char *path, uint32_t src_crc, uint32_t src_size, int w, int h, const uint8_t *rgba);

uint32_t texcache_checksum(const uint8_t *data, size_t len);
