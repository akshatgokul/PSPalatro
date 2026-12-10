// tests/test_robust.c — save/load fuzzing and round-trip properties, seeded determinism across
// antes, and score-math limits. Runs the real game.c run set-up (see tests/host_stubs.c).

#include "tests.h"
#include <stdlib.h>
#include <math.h>
#include "global.h"
#include "core/blinds.h"
#include "core/jokers.h"

void game_start_shop(bool init);
void automated_event_clear();

static uint32_t g_lcg = 1;
static uint32_t next_rand(void)
{
    g_lcg = g_lcg * 1664525u + 1013904223u;
    return g_lcg >> 8;
}

static void start_run(const char *seed, int deck, int stake)
{
    strncpy(g_settings.seed, seed, sizeof(g_settings.seed) - 1);
    g_settings.seed[sizeof(g_settings.seed) - 1] = '\0';
    g_settings.deck = deck;
    g_settings.stake = stake;
    game_init_logic();
}

static uint8_t *serialize_state(const struct GameState *state, size_t *size)
{
    *size = save_serialized_size(state);
    uint8_t *buf = malloc(*size);
    TEST_ASSERT(buf != NULL && save_serialize(state, buf, *size));
    return buf;
}

// a populated mid-run state: jokers, consumables, played hands, shop visited
static void populate(uint32_t salt)
{
    g_game_state.ante = 1 + (int)(salt % 8);
    g_game_state.wealth = (int)(salt % 97);
    for (int i = 0; i < 1 + (int)(salt % 4); i++)
    {
        struct Joker j;
        memset(&j, 0, sizeof(j));
        j.type = (uint8_t)((salt * 7 + i * 13) % JOKER_TYPE_COUNT);
        j.edition = (uint8_t)(salt % 4);
        j.param1 = (int)(salt % 50);
        game_add_joker(&j);
    }
    g_game_state.stats.poker_hands_played[GAME_POKER_HAND_PAIR] = (int)(salt % 20);
    game_start_shop(true);
}

static void test_save_roundtrip_property(void)
{
    // re-serializing a loaded state reproduces the file byte for byte, over many deck x stake x seed combos
    static struct GameState loaded;
    int runs = 0;
    for (int deck = 0; deck < DECK_TYPE_COUNT; deck++)
    {
        for (int stake = 0; stake < STAKE_COUNT; stake++)
        {
            char seed[8] = { (char)('A' + deck), (char)('A' + stake), 'Z', '\0' };
            start_run(seed, deck, stake);
            populate((uint32_t)(deck * 31 + stake));
            size_t size;
            uint8_t *a = serialize_state(&g_game_state, &size);

            memset(&loaded, 0, sizeof(loaded));
            TEST_CASE();
            TEST_ASSERT(save_deserialize(&loaded, a, size));
            TEST_ASSERT_EQ_INT(loaded.selected_deck, deck);
            TEST_ASSERT_EQ_INT(loaded.selected_stake, stake);
            TEST_ASSERT_EQ_INT(loaded.ante, g_game_state.ante);
            TEST_ASSERT_EQ_INT(loaded.wealth, g_game_state.wealth);
            TEST_ASSERT_EQ_INT(loaded.jokers.joker_count, g_game_state.jokers.joker_count);
            TEST_ASSERT_EQ_INT(loaded.full_deck.card_count, g_game_state.full_deck.card_count);

            size_t size2;
            uint8_t *b = serialize_state(&loaded, &size2);
            TEST_ASSERT_EQ_INT((int)size2, (int)size);
            TEST_ASSERT(size2 == size && memcmp(a, b, size) == 0);
            free(a);
            free(b);
            runs++;
        }
    }
    TEST_ASSERT_EQ_INT(runs, DECK_TYPE_COUNT * STAKE_COUNT);
}

static void test_save_fuzz(void)
{
    static struct GameState scratch;
    start_run("FUZZSEED", 0, 0);
    populate(5);
    size_t size;
    uint8_t *good = serialize_state(&g_game_state, &size);
    uint8_t *buf = malloc(size + 64);
    TEST_ASSERT(buf != NULL && save_deserialize(&scratch, good, size));

    g_lcg = 12345;
    int rejected = 0;
    const int mutations = 10000;
    for (int i = 0; i < mutations; i++)
    {
        memcpy(buf, good, size);
        size_t len = size;
        switch (i % 5)
        {
            case 0: len = next_rand() % size; break;                                          // truncated
            case 1: buf[next_rand() % size] ^= (uint8_t)(1u << (next_rand() % 8)); break;     // one bit flipped
            case 2: buf[next_rand() % size] ^= (uint8_t)(1 + next_rand() % 255); break;       // one byte changed
            case 3: buf[8 + next_rand() % 4] ^= (uint8_t)(1 + next_rand() % 255); break;      // version tampered
            case 4: for (size_t k = 0; k < size; k++) buf[k] = (uint8_t)next_rand(); break;   // noise
        }
        // must never crash or read past `len`; every one of these is invalid
        if (!save_deserialize(&scratch, buf, len)) rejected++;
    }
    TEST_CASE();
    TEST_ASSERT_EQ_INT(rejected, mutations);

    // two flips at once and growing garbage tails: no crash (acceptance of trailing bytes is not asserted)
    for (int i = 0; i < 1000; i++)
    {
        memcpy(buf, good, size);
        buf[next_rand() % size] ^= 0xFF;
        buf[next_rand() % size] ^= 0x10;
        (void)save_deserialize(&scratch, buf, size);
        memset(buf + size, 0xA5, 64);
        (void)save_deserialize(&scratch, buf, size + (size_t)(next_rand() % 64));
    }
    TEST_ASSERT(save_deserialize(&scratch, good, size));        // the pristine buffer still loads

    // empty / tiny buffers
    for (size_t len = 0; len < 24 && len < size; len++) TEST_ASSERT(!save_deserialize(&scratch, good, len));
    free(buf);
    free(good);
}

// shop stock, a shuffled deal and the boss rolls for the first antes, as one comparable string
static void fingerprint(const char *seed, char *out, size_t cap)
{
    start_run(seed, 0, 0);
    size_t n = 0;
    for (int ante = 1; ante <= 6; ante++)
    {
        g_game_state.ante = ante;
        game_start_shop(true);
        for (int i = 0; i < g_game_state.shop.item_count && n + 24 < cap; i++)
        {
            const struct Item *it = &g_game_state.shop.items[i];
            int sub = it->type == ITEM_TYPE_JOKER ? it->info.joker.type * 8 + it->info.joker.edition
                    : it->type == ITEM_TYPE_TAROT ? it->info.tarot.type
                    : it->type == ITEM_TYPE_PLANET ? it->info.planet.type
                    : it->type == ITEM_TYPE_SPECTRAL ? it->info.spectral.type : it->info.card.rank * 4 + it->info.card.suit;
            n += (size_t)snprintf(out + n, cap - n, "%d:%d,", (int)it->type, sub);
        }
        for (int i = 0; i < g_game_state.shop.booster_count && n + 24 < cap; i++)
        {
            n += (size_t)snprintf(out + n, cap - n, "b%d.%d,", g_game_state.shop.boosters[i].booster.type, g_game_state.shop.boosters[i].booster.size);
        }
        bool used[GAME_BLIND_TYPE_COUNT] = { false };
        n += (size_t)snprintf(out + n, cap - n, "boss%d;", blind_pick_boss(used, ante, g_blind_types));
    }
    game_start_ingame();
    automated_event_clear();
    for (int i = 0; i < 12 && n + 8 < cap; i++)
    {
        n += (size_t)snprintf(out + n, cap - n, "%d.%d,", g_game_state.current_deck.cards[i]->rank, g_game_state.current_deck.cards[i]->suit);
    }
}

static void test_determinism(void)
{
    static char a[4096], b[4096], c[4096];
    fingerprint("SEEDONE", a, sizeof(a));
    fingerprint("SEEDONE", b, sizeof(b));
    fingerprint("SEEDTWO", c, sizeof(c));
    TEST_CASE();
    TEST_ASSERT(strlen(a) > 200);
    TEST_ASSERT_STR_EQ(a, b);               // same seed -> identical stock, deal and bosses for six antes
    TEST_ASSERT(strcmp(a, c) != 0);         // different seed -> different run

    int distinct = 0;
    char prev[4096] = "";
    for (int i = 0; i < 20; i++)
    {
        char seed[8] = { 'S', 'D', (char)('A' + i), '\0' };
        fingerprint(seed, c, sizeof(c));
        if (strcmp(c, prev) != 0) distinct++;
        strcpy(prev, c);
    }
    TEST_ASSERT_EQ_INT(distinct, 20);
}

// ante 1-39 base scores: finite, positive, non-decreasing; the product of chips x mult stays a finite double
static void test_score_limits(void)
{
    for (int scaling = 0; scaling <= 2; scaling++)
    {
        double prev = 0.0;
        for (int ante = 1; ante <= 39; ante++)
        {
            double s = stake_ante_base_score(scaling, ante);
            TEST_ASSERT(isfinite(s) && s > 0.0 && s >= prev);
            prev = s;
        }
        TEST_CASE();
        TEST_ASSERT(prev > 1e30);           // ante 39 is astronomically large but still a finite double
    }
    TEST_ASSERT_EQ_DBL(stake_ante_base_score(0, 8), 50000, 0);
    TEST_ASSERT_EQ_DBL(stake_ante_base_score(2, 8), 200000, 0);

    // Plain double math: a huge chips x mult saturates to infinity instead of wrapping.
    // Documented cap: scores are doubles (max ~1.8e308); beyond that they read "inf" and always beat the blind.
    volatile double huge = 1e200, product;   // volatile: x87 would keep 1e400 in an extended register
    product = huge * huge;
    double big = product;
    TEST_ASSERT(isinf(big) && big > stake_ante_base_score(2, 39));
    char text[32];
    format_score(big, text, sizeof(text));
    TEST_ASSERT(strlen(text) < sizeof(text));
    format_score(stake_ante_base_score(2, 39), text, sizeof(text));
    TEST_ASSERT(strstr(text, "e") != NULL);
    TEST_ASSERT(joker_mr_bones_saves(big, stake_ante_base_score(0, 39)));
}

int test_robust(void)
{
    g_test_failures = 0;

    test_save_roundtrip_property();
    test_save_fuzz();
    test_determinism();
    test_score_limits();

    if (g_test_failures == 0) printf("test_robust: OK\n");
    return g_test_failures;
}
