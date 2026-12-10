// tests/test_texcache.c — derived texture cache: round trip, invalidation, corruption, failed writes.
// Standalone: gcc -std=gnu99 -DTEST_TEXCACHE_STANDALONE -I../src -o test_texcache.exe ../src/core/texcache.c test_texcache.c

#include "tests.h"
#include "../src/core/texcache.h"
#include <stdlib.h>

#define TC_DIR  "."
#define TC_W    5
#define TC_H    3

static void tc_fill(uint8_t *px)
{
    for (int i = 0; i < TC_W * TC_H * 4; i++) px[i] = (uint8_t)(i * 7 + 1);
}

static long tc_file_size(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fclose(f);
    return n;
}

// Rewrites one byte at offset (negative: from the end).
static void tc_poke(const char *path, long offset, uint8_t value)
{
    FILE *f = fopen(path, "r+b");
    if (!f) return;
    fseek(f, offset, offset < 0 ? SEEK_END : SEEK_SET);
    fputc(value, f);
    fclose(f);
}

static void tc_truncate(const char *path, long keep)
{
    FILE *f = fopen(path, "rb");
    if (!f) return;
    uint8_t buf[512];
    size_t n = fread(buf, 1, (size_t)keep, f);
    fclose(f);
    f = fopen(path, "wb");
    fwrite(buf, 1, n, f);
    fclose(f);
}

int test_texcache(void)
{
    g_test_failures = 0;
    uint8_t px[TC_W * TC_H * 4];
    tc_fill(px);
    char path[128];
    int w = 0, h = 0;

    TEST_CASE();   // path mapping: one flat file per archive entry
    texcache_path(path, sizeof(path), "cache", "resources/textures/1x/Jokers.png");
    TEST_ASSERT_STR_EQ(path, "cache/resources_textures_1x_Jokers.png.ptc");

    texcache_path(path, sizeof(path), TC_DIR, "tc/test.png");
    remove(path);

    TEST_CASE();   // miss when nothing is cached
    TEST_ASSERT(texcache_read(path, 0x1234, 999, &w, &h) == NULL);

    TEST_CASE();   // round trip is lossless
    TEST_ASSERT(texcache_write(path, 0x1234, 999, TC_W, TC_H, px));
    uint8_t *got = texcache_read(path, 0x1234, 999, &w, &h);
    TEST_ASSERT(got != NULL);
    TEST_ASSERT_EQ_INT(w, TC_W);
    TEST_ASSERT_EQ_INT(h, TC_H);
    TEST_ASSERT(got && memcmp(got, px, sizeof(px)) == 0);
    free(got);
    char tmp[160];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    TEST_ASSERT_EQ_INT(tc_file_size(tmp), -1);   // no temp file left behind

    TEST_CASE();   // a new Balatro.exe changes the entry CRC or size: stale entry misses
    TEST_ASSERT(texcache_read(path, 0x1235, 999, &w, &h) == NULL);
    TEST_ASSERT(texcache_read(path, 0x1234, 1000, &w, &h) == NULL);

    TEST_CASE();   // rebuild overwrites the stale file
    px[0] ^= 0xFF;
    TEST_ASSERT(texcache_write(path, 0x9999, 1000, TC_W, TC_H, px));
    got = texcache_read(path, 0x9999, 1000, &w, &h);
    TEST_ASSERT(got && memcmp(got, px, sizeof(px)) == 0);
    free(got);

    long full = tc_file_size(path);
    TEST_CASE();   // flipped pixel byte: checksum rejects it (caller falls back to a full load)
    tc_poke(path, -1, (uint8_t)(px[sizeof(px) - 1] ^ 0x5A));
    TEST_ASSERT(texcache_read(path, 0x9999, 1000, &w, &h) == NULL);

    TEST_CASE();   // corrupted header dimensions are rejected before any big malloc
    TEST_ASSERT(texcache_write(path, 0x9999, 1000, TC_W, TC_H, px));
    tc_poke(path, 16, 0xFF);   // w field -> > TEXCACHE_MAX_DIM
    tc_poke(path, 17, 0xFF);
    TEST_ASSERT(texcache_read(path, 0x9999, 1000, &w, &h) == NULL);

    TEST_CASE();   // truncated file (stick pulled mid-write) misses
    TEST_ASSERT(texcache_write(path, 0x9999, 1000, TC_W, TC_H, px));
    tc_truncate(path, full - 10);
    TEST_ASSERT(texcache_read(path, 0x9999, 1000, &w, &h) == NULL);
    tc_truncate(path, 10);
    TEST_ASSERT(texcache_read(path, 0x9999, 1000, &w, &h) == NULL);

    TEST_CASE();   // trailing junk misses
    TEST_ASSERT(texcache_write(path, 0x9999, 1000, TC_W, TC_H, px));
    FILE *f = fopen(path, "ab");
    fputc(0, f);
    fclose(f);
    TEST_ASSERT(texcache_read(path, 0x9999, 1000, &w, &h) == NULL);

    TEST_CASE();   // unwritable location (stick missing / locked): write reports false, nothing left behind
    TEST_ASSERT(!texcache_write("no_such_dir_tc/x.ptc", 1, 1, TC_W, TC_H, px));
    TEST_ASSERT_EQ_INT(tc_file_size("no_such_dir_tc/x.ptc.tmp"), -1);
    TEST_ASSERT(!texcache_write(path, 1, 1, 0, TC_H, px));
    TEST_ASSERT(!texcache_write(path, 1, 1, TC_W, TC_H, NULL));

    remove(path);
    return g_test_failures;
}

#ifdef TEST_TEXCACHE_STANDALONE
int g_test_failures, g_test_assertions, g_test_cases;
int main(void)
{
    int fails = test_texcache();
    printf("texcache: %d cases, %d assertions, %d failures\n", g_test_cases, g_test_assertions, fails);
    return fails != 0;
}
#endif
