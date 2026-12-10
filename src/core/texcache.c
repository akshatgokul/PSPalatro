#include "texcache.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEXCACHE_MAGIC   0x31435450u   // "PTC1" little-endian
#define TEXCACHE_VERSION 1u

// Native-endian header; the cache never leaves the device that wrote it (PSP and x86 hosts are both LE).
struct TexCacheHeader
{
    uint32_t magic, version, src_crc, src_size, w, h, sum;
};

void texcache_path(char *out, size_t out_size, const char *dir, const char *entry)
{
    int n = snprintf(out, out_size, "%s/%s.ptc", dir, entry);
    if (n < 0 || out_size == 0) return;
    for (char *p = out + strlen(dir) + 1; *p; p++)
    {
        if (*p == '/' || *p == '\\') *p = '_';
    }
}

uint32_t texcache_checksum(const uint8_t *data, size_t len)
{
    uint32_t h = 2166136261u;   // FNV-1a
    for (size_t i = 0; i < len; i++) h = (h ^ data[i]) * 16777619u;
    return h;
}

uint8_t *texcache_read(const char *path, uint32_t src_crc, uint32_t src_size, int *w, int *h)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;

    struct TexCacheHeader hd;
    uint8_t *data = NULL;
    if (fread(&hd, sizeof(hd), 1, f) != 1) goto fail;
    if (hd.magic != TEXCACHE_MAGIC || hd.version != TEXCACHE_VERSION) goto fail;
    if (hd.src_crc != src_crc || hd.src_size != src_size) goto fail;
    if (hd.w == 0 || hd.h == 0 || hd.w > TEXCACHE_MAX_DIM || hd.h > TEXCACHE_MAX_DIM) goto fail;

    size_t len = (size_t)hd.w * hd.h * 4;
    data = (uint8_t *)malloc(len);
    if (data == NULL) goto fail;
    if (fread(data, 1, len, f) != len || fgetc(f) != EOF) goto fail;   // truncated or trailing junk
    if (texcache_checksum(data, len) != hd.sum) goto fail;

    fclose(f);
    *w = (int)hd.w;
    *h = (int)hd.h;
    return data;

fail:
    free(data);
    fclose(f);
    return NULL;
}

bool texcache_write(const char *path, uint32_t src_crc, uint32_t src_size, int w, int h, const uint8_t *rgba)
{
    if (rgba == NULL || w <= 0 || h <= 0 || w > TEXCACHE_MAX_DIM || h > TEXCACHE_MAX_DIM) return false;

    char tmp[256];
    if (snprintf(tmp, sizeof(tmp), "%s.tmp", path) >= (int)sizeof(tmp)) return false;

    size_t len = (size_t)w * h * 4;
    struct TexCacheHeader hd = { TEXCACHE_MAGIC, TEXCACHE_VERSION, src_crc, src_size,
                                 (uint32_t)w, (uint32_t)h, texcache_checksum(rgba, len) };

    FILE *f = fopen(tmp, "wb");
    if (f == NULL) return false;
    bool ok = fwrite(&hd, sizeof(hd), 1, f) == 1 && fwrite(rgba, 1, len, f) == len;
    if (fclose(f) != 0) ok = false;   // a full stick often only reports at close
    if (ok)
    {
        remove(path);   // rename does not replace an existing file on every libc
        ok = rename(tmp, path) == 0;
    }
    if (!ok) remove(tmp);
    return ok;
}
