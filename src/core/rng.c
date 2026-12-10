#include "rng.h"

// core/rng.c — 64-bit LCG per stream with splitmix64 output mixing.
// Each stream is seeded from the run seed mixed with a per-stream salt,
// so streams stay independent no matter in which order they are drawn.

#include <string.h>

static uint64_t g_rng_states[RNG_STREAM_COUNT];
static char g_rng_seed[16];

static uint64_t splitmix64(uint64_t x)
{
    x += 0x9E3779B97F4A7C15ULL;
    uint64_t z = x;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

// Stable string hash (djb2, 64-bit) for the run seed.
static uint64_t hash_seed_string(const char *seed)
{
    uint64_t hash = 5381ULL;
    for (const char *p = seed; *p != '\0'; p++)
    {
        hash = ((hash << 5) + hash) + (uint64_t)(unsigned char)*p;
    }
    return hash;
}

void rng_set_seed(const char *seed)
{
    uint64_t master = hash_seed_string(seed);

    strncpy(g_rng_seed, seed, sizeof(g_rng_seed) - 1);
    g_rng_seed[sizeof(g_rng_seed) - 1] = '\0';

    for (int i = 0; i < RNG_STREAM_COUNT; i++)
    {
        g_rng_states[i] = splitmix64(master ^ (0x9E3779B97F4A7C15ULL * (uint64_t)(i + 1)));
    }
}

const char *rng_get_seed()
{
    return g_rng_seed;
}

uint64_t rng_next(int stream)
{
    if (stream < 0 || stream >= RNG_STREAM_COUNT) stream = RNG_STREAM_OTHER;

    uint64_t s = g_rng_states[stream];
    // 64-bit LCG (Knuth constants), full period 2^64.
    s = s * 6364136223846793005ULL + 1442695040888963407ULL;
    g_rng_states[stream] = s;

    // Output mix to avoid low-bit correlation.
    return splitmix64(s);
}

int rng_range(int stream, int min, int max)
{
    if (max < min) return min;
    if (max == min) return min;

    uint64_t span = (uint64_t)max - (uint64_t)min + 1ULL;
    return min + (int)(rng_next(stream) % span);
}

double rng_double(int stream, double min, double max)
{
    if (max <= min) return min;

    return min + ((double)(rng_next(stream) >> 11) * (1.0 / 9007199254740992.0)) * (max - min);
}

float rng_float(int stream, float min, float max)
{
    return (float)rng_double(stream, (double)min, (double)max);
}

bool rng_chance(int stream, int num, int den)
{
    if (num <= 0) return false;
    if (num >= den) return true;

    return rng_range(stream, 0, den - 1) < num;
}

void rng_get_state(uint64_t states[RNG_STREAM_COUNT])
{
    for (int i = 0; i < RNG_STREAM_COUNT; i++)
    {
        states[i] = g_rng_states[i];
    }
}

void rng_set_state(const uint64_t states[RNG_STREAM_COUNT])
{
    for (int i = 0; i < RNG_STREAM_COUNT; i++)
    {
        g_rng_states[i] = states[i];
    }
}
