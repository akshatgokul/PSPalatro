// tests/test_rng.c — seeded determinism and stream separation.

#include "tests.h"
#include "../src/core/rng.h"

int test_rng(void)
{
    g_test_failures = 0;

    // ---------- determinism ----------
    {
        rng_set_seed("GLMTEST");

        uint64_t first[32];
        for (int i = 0; i < 32; i++)
        {
            first[i] = rng_next(i % RNG_STREAM_COUNT);
        }

        rng_set_seed("GLMTEST");
        for (int i = 0; i < 32; i++)
        {
            TEST_ASSERT_EQ_INT((int)rng_next(i % RNG_STREAM_COUNT), (int)first[i]);
        }
    }

    // ---------- different seeds diverge ----------
    {
        rng_set_seed("AAAAAAA1");
        uint64_t a = rng_next(RNG_STREAM_OTHER);
        uint64_t b = rng_next(RNG_STREAM_OTHER);
        rng_set_seed("AAAAAAA2");
        uint64_t c = rng_next(RNG_STREAM_OTHER);
        TEST_ASSERT(a != c);
        TEST_ASSERT(b != rng_next(RNG_STREAM_OTHER) || a != b);
    }

    // ---------- stream separation ----------
    {
        rng_set_seed("STREAMS");

        // consume the joker stream heavily
        for (int i = 0; i < 100; i++)
        {
            (void)rng_next(RNG_STREAM_JOKER);
            (void)rng_range(RNG_STREAM_JOKER, 0, 999);
        }

        uint64_t event_a = rng_next(RNG_STREAM_EVENT);

        // reset and consume nothing from joker
        rng_set_seed("STREAMS");
        uint64_t event_b = rng_next(RNG_STREAM_EVENT);

        TEST_ASSERT_EQ_INT((int)event_a, (int)event_b);
    }

    // ---------- range bounds ----------
    {
        rng_set_seed("BOUNDS");
        for (int i = 0; i < 1000; i++)
        {
            int v = rng_range(RNG_STREAM_OTHER, -3, 7);
            TEST_ASSERT(v >= -3 && v <= 7);
        }
        TEST_ASSERT_EQ_INT(rng_range(RNG_STREAM_OTHER, 5, 5), 5);
    }

    // ---------- chance ----------
    {
        rng_set_seed("CHANCE");

        // p=1 must always hit, p=0 never
        for (int i = 0; i < 10; i++)
        {
            TEST_ASSERT(rng_chance(RNG_STREAM_EVENT, 1, 1));
            TEST_ASSERT(!rng_chance(RNG_STREAM_EVENT, 0, 4));
        }

        // statistical sanity: 1-in-4 over 4000 rolls within +/-5%
        int hits = 0;
        for (int i = 0; i < 4000; i++)
        {
            if (rng_chance(RNG_STREAM_EVENT, 1, 4)) hits++;
        }
        TEST_ASSERT(hits > 800 && hits < 1200);
    }

    // ---------- state save/restore ----------
    {
        rng_set_seed("STATE");
        for (int i = 0; i < 10; i++) (void)rng_next(RNG_STREAM_BLIND);

        uint64_t states[RNG_STREAM_COUNT];
        rng_get_state(states);

        uint64_t next_a = rng_next(RNG_STREAM_BLIND);
        uint64_t follow_a = rng_next(RNG_STREAM_BLIND);

        rng_set_state(states);
        TEST_ASSERT_EQ_INT((int)rng_next(RNG_STREAM_BLIND), (int)next_a);
        TEST_ASSERT_EQ_INT((int)rng_next(RNG_STREAM_BLIND), (int)follow_a);
    }

    // ---------- seed accessor ----------
    {
        rng_set_seed("SEEDED");
        TEST_ASSERT_STR_EQ(rng_get_seed(), "SEEDED");
    }

    if (g_test_failures == 0) printf("test_rng: OK\n");
    return g_test_failures;
}
