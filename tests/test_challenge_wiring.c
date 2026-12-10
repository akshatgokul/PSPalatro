// tests/test_challenge_wiring.c — challenges wired into the run: setup, cashout rules, bans, pinned joker, save.

#include "tests.h"
#include "../src/global.h"
#include "../src/core/save.h"
#include "../src/core/spectral.h"
#include "../src/core/blinds.h"
#include "../src/core/tags.h"

static int idx(const char *id)
{
    for (int i = 0; i < CHALLENGE_COUNT; i++)
        if (strcmp(g_challenges[i].id, id) == 0) return i;
    g_test_failures++;
    printf("FAIL challenge %s missing\n", id);
    return 0;
}

static void start(int challenge)
{
    memset(&g_game_state, 0, sizeof(g_game_state));
    event_init();
    automated_event_clear();
    game_new_challenge_run(challenge, "CHWIRE");
}

static void t_setup(void)
{
    TEST_CASE();
    int k = idx("c_knife_1");
    start(k);
    TEST_ASSERT_EQ_INT(g_game_state.challenge, k);
    TEST_ASSERT(challenge_active() == &g_challenges[k]);
    TEST_ASSERT_EQ_INT(g_game_state.selected_stake, 0);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.joker_count, 1);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[0].type, JOKER_TYPE_CEREMONIAL_DAGGER);
    TEST_ASSERT(g_game_state.jokers.jokers[0].pinned);
    TEST_ASSERT_EQ_INT(g_game_state.full_deck.card_count, 52);

    // Jokerless: modifiers override the starting values, no deck bonuses
    start(idx("c_jokerless_1"));
    TEST_ASSERT_EQ_INT(g_game_state.joker_slots, 0);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.joker_count, 0);

    // a normal run afterwards is not a challenge
    game_new_run(DECK_RED, STAKE_WHITE, "CHWIRE");
    TEST_ASSERT_EQ_INT(g_game_state.challenge, -1);
    TEST_ASSERT(challenge_active() == NULL);
    TEST_ASSERT_EQ_INT(g_game_state.total_discards, g_settings.discards + 1);   // Red Deck bonus is back
}

static void t_cashout(void)
{
    TEST_CASE();
    start(idx("c_omelette_1"));    // no_reward, no_extra_hand_money, no_interest
    TEST_ASSERT_EQ_INT(deck_money_per_hand(&g_game_state), 0);
    TEST_ASSERT(!deck_has_interest(&g_game_state));
    TEST_ASSERT_EQ_INT(challenge_blind_reward(challenge_active(), GAME_BLIND_SMALL, 3), 0);
    game_new_run(DECK_RED, STAKE_WHITE, "CHWIRE");
    TEST_ASSERT_EQ_INT(deck_money_per_hand(&g_game_state), 1);
    TEST_ASSERT(deck_has_interest(&g_game_state));
}

static void t_pinned(void)
{
    TEST_CASE();
    start(idx("c_knife_1"));
    struct Joker j;
    memset(&j, 0, sizeof(j));
    j.type = JOKER_TYPE_JOKER;
    game_add_joker(&j);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.joker_count, 2);
    TEST_ASSERT(!game_reorder_begin(EVENT_CARD_LOCATION_JOKER, 0));          // cannot pick up the pinned joker
    TEST_ASSERT(game_reorder_begin(EVENT_CARD_LOCATION_JOKER, 1));
    TEST_ASSERT(!game_reorder_step(-1));                                     // cannot swap past it
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[0].type, JOKER_TYPE_CEREMONIAL_DAGGER);
    game_reorder_cancel();
}

static void t_save(void)
{
    TEST_CASE();
    int k = idx("c_knife_1");
    start(k);
    size_t n = save_serialized_size(&g_game_state);
    uint8_t *buf = malloc(n);
    TEST_ASSERT(save_serialize(&g_game_state, buf, n));
    g_game_state.challenge = -1;
    g_game_state.jokers.jokers[0].pinned = false;
    TEST_ASSERT(save_deserialize(&g_game_state, buf, n));
    TEST_ASSERT_EQ_INT(g_game_state.challenge, k);
    TEST_ASSERT(g_game_state.jokers.jokers[0].pinned);
    free(buf);

    game_new_run(DECK_RED, STAKE_WHITE, "CHWIRE");     // no challenge round-trips as none
    n = save_serialized_size(&g_game_state);
    buf = malloc(n);
    TEST_ASSERT(save_serialize(&g_game_state, buf, n));
    g_game_state.challenge = 3;
    TEST_ASSERT(save_deserialize(&g_game_state, buf, n));
    TEST_ASSERT_EQ_INT(g_game_state.challenge, -1);
    free(buf);
}

// Every challenge: banned things never come out of the pickers.
static void t_bans(void)
{
    for (int c = 0; c < CHALLENGE_COUNT; c++)
    {
        TEST_CASE();
        start(c);
        const struct ChallengeDef *ch = &g_challenges[c];
        for (int n = 0; n < 150; n++)
        {
            int none[1] = { -1 };
            TEST_ASSERT(!challenge_is_banned(ch, CH_BAN_JOKER, game_util_get_new_joker_type(none, 0, false)));
            TEST_ASSERT(!challenge_is_banned(ch, CH_BAN_TAROT, game_util_get_new_tarot_type(none, 0)));
            TEST_ASSERT(!challenge_is_banned(ch, CH_BAN_SPECTRAL, spectral_pick_type(none, 0)));
            TEST_ASSERT(!challenge_is_banned(ch, CH_BAN_TAG, tag_pick_next(1 + n % 8)));
            int v = voucher_pick_next(&g_game_state, NULL, 0);
            TEST_ASSERT(v < 0 || !challenge_is_banned(ch, CH_BAN_VOUCHER, v));
            bool used[GAME_BLIND_TYPE_COUNT] = { false };
            TEST_ASSERT(!challenge_is_banned(ch, CH_BAN_BLIND, blind_pick_boss(used, 1 + n % 8, g_blind_types)));
            int bt, bs;
            game_util_get_new_booster_pack(&bt, &bs);
            TEST_ASSERT(!challenge_is_banned(ch, CH_BAN_BOOSTER, bt));
            if (ch->no_shop_jokers) TEST_ASSERT(voucher_roll_shop_item_type(&g_game_state, 2.0) != ITEM_TYPE_JOKER);
        }
    }
}

int test_challenge_wiring(void)
{
    g_test_failures = 0;
    t_setup();
    t_cashout();
    t_pinned();
    t_save();
    t_bans();
    game_new_run(DECK_RED, STAKE_WHITE, "CHWIRE");
    return g_test_failures;
}
