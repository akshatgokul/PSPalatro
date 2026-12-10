// tests/test_challenges.c — challenge data (balatro_src/challenges.lua + 1.0.1f bans) and rule engine.
// Expected values below are transcribed by hand from the Lua, independent of tools/gen_challenges.py.

#include "tests.h"
#include "../src/core/challenges.h"
#include "../src/core/tags.h"
#include "../src/core/vouchers.h"

#define U CH_UNSET

static const struct ChallengeDef *find(const char *id)
{
    for (int i = 0; i < CHALLENGE_COUNT; i++)
        if (strcmp(g_challenges[i].id, id) == 0) return &g_challenges[i];
    printf("FAIL challenge %s missing\n", id);
    g_test_failures++;
    return &g_challenges[0];
}

// A neutral record for rule keys no vanilla challenge uses (set_seed, consumable_slots, reroll_cost).
static struct ChallengeDef blank(void)
{
    struct ChallengeDef c;
    memset(&c, 0, sizeof c);
    c.id = "c_test"; c.name = "TEST";
    c.dollars = c.hands = c.discards = c.hand_size = c.joker_slots = c.consumable_slots = c.reroll_cost = U;
    return c;
}

static void t_count(void)
{
    TEST_ASSERT_EQ_INT(CHALLENGE_COUNT, 20);   // challenges.lua has 20 live entries (TEST is commented out)
    for (int i = 0; i < CHALLENGE_COUNT; i++)
        for (int j = i + 1; j < CHALLENGE_COUNT; j++)
            TEST_ASSERT(strcmp(g_challenges[i].id, g_challenges[j].id) != 0);
    TEST_ASSERT_STR_EQ(g_challenges[0].name, "The Omelette");
    TEST_ASSERT_STR_EQ(g_challenges[19].name, "Jokerless");
    TEST_ASSERT_STR_EQ(find("c_knife_1")->name, "On a Knife's Edge");
}

static void t_no_reward(void)
{
    const struct ChallengeDef *om = find("c_omelette_1");
    for (int s = CH_SLOT_SMALL; s <= CH_SLOT_BOSS; s++)
    {
        TEST_ASSERT(challenge_no_reward(om, s));
        TEST_ASSERT_EQ_INT(challenge_blind_reward(om, s, 5), 0);
        TEST_ASSERT(!challenge_no_reward(NULL, s));
        TEST_ASSERT_EQ_INT(challenge_blind_reward(NULL, s, 5), 5);
    }
    TEST_ASSERT(!challenge_no_reward(find("c_cruelty_1"), CH_SLOT_SMALL));
}

static void t_no_reward_specific(void)
{
    const struct ChallengeDef *cr = find("c_cruelty_1");
    TEST_ASSERT(challenge_no_reward_specific(cr, CH_SLOT_SMALL));
    TEST_ASSERT(challenge_no_reward_specific(cr, CH_SLOT_BIG));
    TEST_ASSERT(!challenge_no_reward_specific(cr, CH_SLOT_BOSS));
    TEST_ASSERT_EQ_INT(challenge_blind_reward(cr, CH_SLOT_SMALL, 3), 0);
    TEST_ASSERT_EQ_INT(challenge_blind_reward(cr, CH_SLOT_BIG, 4), 0);
    TEST_ASSERT_EQ_INT(challenge_blind_reward(cr, CH_SLOT_BOSS, 5), 5);
    TEST_ASSERT_EQ_INT(challenge_blind_reward(cr, 7, 8), 8);   // out-of-range slot counts as Boss
    TEST_ASSERT_EQ_INT(challenge_blind_reward(find("c_omelette_1"), 7, 5), 0);
    TEST_ASSERT(!challenge_no_reward_specific(NULL, CH_SLOT_SMALL));
    TEST_ASSERT(!challenge_no_reward_specific(cr, -1));
}

static void t_no_extra_hand_money(void)
{
    TEST_ASSERT_EQ_INT(challenge_money_per_hand(find("c_omelette_1"), 1), 0);
    TEST_ASSERT_EQ_INT(challenge_money_per_hand(find("c_mad_world_1"), 2), 0);
    TEST_ASSERT_EQ_INT(challenge_money_per_hand(find("c_cruelty_1"), 1), 1);
    TEST_ASSERT_EQ_INT(challenge_money_per_hand(NULL, 1), 1);
}

static void t_no_interest(void)
{
    TEST_ASSERT(!challenge_interest_enabled(find("c_omelette_1"), true));
    TEST_ASSERT(!challenge_interest_enabled(find("c_mad_world_1"), true));
    TEST_ASSERT(challenge_interest_enabled(find("c_rich_1"), true));
    TEST_ASSERT(!challenge_interest_enabled(find("c_rich_1"), false));   // Green Deck still wins
    TEST_ASSERT(challenge_interest_enabled(NULL, true));
}

static void t_no_shop_jokers(void)
{
    TEST_ASSERT(!challenge_shop_jokers_enabled(find("c_bram_poker_1")));
    TEST_ASSERT(!challenge_shop_jokers_enabled(find("c_jokerless_1")));
    TEST_ASSERT(challenge_shop_jokers_enabled(find("c_omelette_1")));
    TEST_ASSERT(challenge_shop_jokers_enabled(NULL));
}

static void t_set_seed(void)
{
    struct ChallengeDef c = blank();
    TEST_ASSERT(challenge_set_seed(&c) == NULL);
    c.set_seed = "SEEDEEDS";
    TEST_ASSERT_STR_EQ(challenge_set_seed(&c), "SEEDEEDS");
    TEST_ASSERT(challenge_set_seed(NULL) == NULL);
    for (int i = 0; i < CHALLENGE_COUNT; i++)
        TEST_ASSERT(g_challenges[i].set_seed == NULL);   // no vanilla challenge is seeded
}

static void t_joker_slots(void)
{
    TEST_ASSERT_EQ_INT(challenge_joker_slots(find("c_jokerless_1"), 5), 0);
    TEST_ASSERT_EQ_INT(challenge_joker_slots(find("c_cruelty_1"), 5), 3);
    TEST_ASSERT_EQ_INT(challenge_joker_slots(find("c_omelette_1"), 5), 5);
    TEST_ASSERT_EQ_INT(challenge_joker_slots(NULL, 6), 6);
}

static void t_hands(void)
{
    TEST_ASSERT_EQ_INT(challenge_hands(find("c_golden_needle_1"), 4), 1);
    TEST_ASSERT_EQ_INT(challenge_hands(find("c_blast_off_1"), 4), 2);
    TEST_ASSERT_EQ_INT(challenge_hands(find("c_omelette_1"), 4), 4);
    TEST_ASSERT_EQ_INT(challenge_hands(NULL, 4), 4);
}

static void t_discards(void)
{
    TEST_ASSERT_EQ_INT(challenge_discards(find("c_five_card_1"), 3), 6);
    TEST_ASSERT_EQ_INT(challenge_discards(find("c_blast_off_1"), 3), 2);
    TEST_ASSERT_EQ_INT(challenge_discards(find("c_xray_1"), 3), 3);
    TEST_ASSERT_EQ_INT(challenge_discards(NULL, 3), 3);
}

static void t_hand_size(void)
{
    TEST_ASSERT_EQ_INT(challenge_hand_size(find("c_luxury_1"), 8), 10);
    TEST_ASSERT_EQ_INT(challenge_hand_size(find("c_five_card_1"), 8), 5);
    TEST_ASSERT_EQ_INT(challenge_hand_size(find("c_medusa_1"), 8), 8);
    TEST_ASSERT_EQ_INT(challenge_hand_size(NULL, 8), 8);
}

static void t_dollars(void)
{
    TEST_ASSERT_EQ_INT(challenge_dollars(find("c_rich_1"), 4), 100);
    TEST_ASSERT_EQ_INT(challenge_dollars(find("c_golden_needle_1"), 4), 10);
    TEST_ASSERT_EQ_INT(challenge_dollars(find("c_inflation_1"), 4), 4);
    TEST_ASSERT_EQ_INT(challenge_dollars(NULL, 4), 4);
}

static void t_consumable_slots(void)
{
    struct ChallengeDef c = blank();
    TEST_ASSERT_EQ_INT(challenge_consumable_slots(&c, 2), 2);
    c.consumable_slots = 3;
    TEST_ASSERT_EQ_INT(challenge_consumable_slots(&c, 2), 3);
    c.consumable_slots = 0;   // 0 is a real value, not "unset"
    TEST_ASSERT_EQ_INT(challenge_consumable_slots(&c, 2), 0);
    TEST_ASSERT_EQ_INT(challenge_consumable_slots(NULL, 2), 2);
}

static void t_reroll_cost(void)
{
    struct ChallengeDef c = blank();
    TEST_ASSERT_EQ_INT(challenge_reroll_cost(&c, 5), 5);
    c.reroll_cost = 10;
    TEST_ASSERT_EQ_INT(challenge_reroll_cost(&c, 5), 10);
    TEST_ASSERT_EQ_INT(challenge_reroll_cost(NULL, 5), 5);
    for (int i = 0; i < CHALLENGE_COUNT; i++)
        TEST_ASSERT_EQ_INT(g_challenges[i].reroll_cost, U);
}

static void t_banned(void)
{
    const struct ChallengeDef *om = find("c_omelette_1"), *fr = find("c_fragile_1"), *jl = find("c_jokerless_1");
    TEST_ASSERT(challenge_is_banned(om, CH_BAN_VOUCHER, VOUCHER_SEED_MONEY));
    TEST_ASSERT(challenge_is_banned(om, CH_BAN_JOKER, JOKER_TYPE_GOLDEN_JOKER));
    TEST_ASSERT(!challenge_is_banned(om, CH_BAN_JOKER, JOKER_TYPE_EGG));
    TEST_ASSERT(challenge_is_banned(fr, CH_BAN_TAROT, TAROT_TYPE_HIEROPHANT));     // Lua spells it c_heirophant
    TEST_ASSERT(challenge_is_banned(fr, CH_BAN_SPECTRAL, SPECTRAL_TYPE_FAMILIAR));
    TEST_ASSERT(challenge_is_banned(fr, CH_BAN_BOOSTER, BOOSTER_PACK_TYPE_STANDARD));
    TEST_ASSERT(challenge_is_banned(fr, CH_BAN_TAG, TAG_STANDARD));
    TEST_ASSERT(!challenge_is_banned(fr, CH_BAN_BOOSTER, BOOSTER_PACK_TYPE_BUFFOON));
    TEST_ASSERT(challenge_is_banned(jl, CH_BAN_BOOSTER, BOOSTER_PACK_TYPE_BUFFOON));
    TEST_ASSERT(challenge_is_banned(jl, CH_BAN_TAG, TAG_HOLOGRAPHIC));
    // kind matters: TAG_RARE (1) is banned on Jokerless, TAROT 1 (Magician) is not
    TEST_ASSERT(challenge_is_banned(jl, CH_BAN_TAG, TAG_RARE));
    TEST_ASSERT(!challenge_is_banned(jl, CH_BAN_TAROT, TAG_RARE));
    // 1.0.1f additions
    TEST_ASSERT(challenge_is_banned(jl, CH_BAN_TAG, TAG_TOP_UP));
    TEST_ASSERT(challenge_is_banned(jl, CH_BAN_VOUCHER, VOUCHER_ANTIMATTER));
    TEST_ASSERT(challenge_is_banned(jl, CH_BAN_BLIND, GAME_BLIND_CRIMSON_HEART));
    TEST_ASSERT(challenge_is_banned(jl, CH_BAN_BLIND, GAME_BLIND_VERDANT_LEAF));
    TEST_ASSERT(challenge_is_banned(jl, CH_BAN_BLIND, GAME_BLIND_AMBER_ACORN));
    TEST_ASSERT(challenge_is_banned(find("c_typecast_1"), CH_BAN_BLIND, GAME_BLIND_VERDANT_LEAF));
    TEST_ASSERT(challenge_is_banned(find("c_non_perishable_1"), CH_BAN_BLIND, GAME_BLIND_VERDANT_LEAF));
    TEST_ASSERT(challenge_is_banned(find("c_non_perishable_1"), CH_BAN_JOKER, JOKER_TYPE_SELTZER));
    TEST_ASSERT(challenge_is_banned(find("c_mad_world_1"), CH_BAN_BLIND, GAME_BLIND_PLANT));
    TEST_ASSERT(!challenge_is_banned(NULL, CH_BAN_JOKER, JOKER_TYPE_JOKER));
}

// Start state of every record: modifiers, first joker, counts.
static const struct
{
    const char *id;
    int dollars, hands, discards, hand_size, joker_slots;
    int jokers, joker0, eternal0, pinned0, edition0;
    int consumables, vouchers, cards, bans;
} k_start[CHALLENGE_COUNT] = {
    { "c_omelette_1",       U,   U, U, U,  U, 5, JOKER_TYPE_EGG,               0, 0, CARD_EDITION_BASE,     0, 0, 0,  6 },
    { "c_city_1",           U,   U, U, U,  U, 2, JOKER_TYPE_RIDE_THE_BUS,      1, 0, CARD_EDITION_BASE,     0, 0, 52, 0 },
    { "c_rich_1",           100, U, U, U,  U, 0, -1,                           0, 0, 0,                     0, 2, 0,  0 },
    { "c_knife_1",          U,   U, U, U,  U, 1, JOKER_TYPE_CEREMONIAL_DAGGER, 1, 1, CARD_EDITION_BASE,     0, 0, 0,  0 },
    { "c_xray_1",           U,   U, U, U,  U, 0, -1,                           0, 0, 0,                     0, 0, 0,  0 },
    { "c_mad_world_1",      U,   U, U, U,  U, 2, JOKER_TYPE_PAREIDOLIA,        1, 0, CARD_EDITION_NEGATIVE, 0, 0, 32, 1 },
    { "c_luxury_1",         U,   U, U, 10, U, 0, -1,                           0, 0, 0,                     0, 0, 0,  0 },
    { "c_non_perishable_1", U,   U, U, U,  U, 0, -1,                           0, 0, 0,                     0, 0, 0,  12 },
    { "c_medusa_1",         U,   U, U, U,  U, 1, JOKER_TYPE_MARBLE_JOKER,      1, 0, CARD_EDITION_BASE,     0, 0, 52, 0 },
    { "c_double_nothing_1", U,   U, U, U,  U, 0, -1,                           0, 0, 0,                     0, 0, 52, 0 },
    { "c_typecast_1",       U,   U, U, U,  U, 0, -1,                           0, 0, 0,                     0, 0, 0,  1 },
    { "c_inflation_1",      U,   U, U, U,  U, 1, JOKER_TYPE_CREDIT_CARD,       0, 0, CARD_EDITION_BASE,     0, 0, 0,  2 },
    { "c_bram_poker_1",     U,   U, U, U,  U, 1, JOKER_TYPE_VAMPIRE,           1, 0, CARD_EDITION_BASE,     2, 2, 0,  0 },
    { "c_fragile_1",        U,   U, U, U,  U, 2, JOKER_TYPE_OOPS_ALL_6S,       1, 0, CARD_EDITION_NEGATIVE, 0, 0, 52, 18 },
    { "c_monolith_1",       U,   U, U, U,  U, 2, JOKER_TYPE_OBELISK,           1, 0, CARD_EDITION_BASE,     0, 0, 0,  0 },
    { "c_blast_off_1",      U,   2, 2, U,  4, 2, JOKER_TYPE_CONSTELLATION,     1, 0, CARD_EDITION_BASE,     0, 2, 0,  3 },
    { "c_five_card_1",      U,   U, 6, 5,  7, 2, JOKER_TYPE_CARD_SHARP,        0, 0, CARD_EDITION_BASE,     0, 0, 0,  3 },
    { "c_golden_needle_1",  10,  1, 6, U,  U, 1, JOKER_TYPE_CREDIT_CARD,       0, 0, CARD_EDITION_BASE,     0, 0, 0,  3 },
    { "c_cruelty_1",        U,   U, U, U,  3, 0, -1,                           0, 0, 0,                     0, 0, 0,  0 },
    { "c_jokerless_1",      U,   U, U, U,  0, 0, -1,                           0, 0, 0,                     0, 0, 0,  16 },
};

static void t_start_records(void)
{
    for (int i = 0; i < CHALLENGE_COUNT; i++)
    {
        const struct ChallengeDef *c = &g_challenges[i];
        TEST_CASE();
        TEST_ASSERT_STR_EQ(c->id, k_start[i].id);   // Lua order
        TEST_ASSERT_EQ_INT(c->dollars, k_start[i].dollars);
        TEST_ASSERT_EQ_INT(c->hands, k_start[i].hands);
        TEST_ASSERT_EQ_INT(c->discards, k_start[i].discards);
        TEST_ASSERT_EQ_INT(c->hand_size, k_start[i].hand_size);
        TEST_ASSERT_EQ_INT(c->joker_slots, k_start[i].joker_slots);
        TEST_ASSERT_EQ_INT(c->consumable_slots, U);
        TEST_ASSERT_EQ_INT(c->joker_count, k_start[i].jokers);
        if (c->joker_count > 0)
        {
            TEST_ASSERT_EQ_INT(c->jokers[0].type, k_start[i].joker0);
            TEST_ASSERT_EQ_INT(c->jokers[0].eternal, k_start[i].eternal0);
            TEST_ASSERT_EQ_INT(c->jokers[0].pinned, k_start[i].pinned0);
            TEST_ASSERT_EQ_INT(c->jokers[0].edition, k_start[i].edition0);
        }
        TEST_ASSERT_EQ_INT(c->consumable_count, k_start[i].consumables);
        TEST_ASSERT_EQ_INT(c->voucher_count, k_start[i].vouchers);
        TEST_ASSERT_EQ_INT(c->card_count, k_start[i].cards);
        TEST_ASSERT_EQ_INT(c->bans != NULL, k_start[i].bans > 0);
        TEST_ASSERT_EQ_INT(c->ban_count, k_start[i].bans);
    }
}

static void t_start_details(void)
{
    // only Knife's Edge pins a joker
    int pinned = 0;
    for (int i = 0; i < CHALLENGE_COUNT; i++)
        for (int j = 0; j < g_challenges[i].joker_count; j++)
            pinned += g_challenges[i].jokers[j].pinned;
    TEST_ASSERT_EQ_INT(pinned, 1);

    const struct ChallengeDef *bp = find("c_bram_poker_1"), *ro = find("c_rich_1"), *bo = find("c_blast_off_1");
    TEST_ASSERT_EQ_INT(bp->consumables[0].kind, CH_CONS_TAROT);
    TEST_ASSERT_EQ_INT(bp->consumables[0].type, TAROT_TYPE_EMPRESS);
    TEST_ASSERT_EQ_INT(bp->consumables[1].type, TAROT_TYPE_EMPEROR);
    TEST_ASSERT_EQ_INT(bp->vouchers[0], VOUCHER_MAGIC_TRICK);
    TEST_ASSERT_EQ_INT(bp->vouchers[1], VOUCHER_ILLUSION);
    TEST_ASSERT_EQ_INT(ro->vouchers[0], VOUCHER_SEED_MONEY);
    TEST_ASSERT_EQ_INT(ro->vouchers[1], VOUCHER_MONEY_TREE);
    TEST_ASSERT_EQ_INT(bo->vouchers[1], VOUCHER_PLANET_TYCOON);
    TEST_ASSERT_EQ_INT(bo->jokers[1].type, JOKER_TYPE_ROCKET);
    TEST_ASSERT_EQ_INT(find("c_mad_world_1")->jokers[1].type, JOKER_TYPE_BUSINESS_CARD);
    TEST_ASSERT_EQ_INT(find("c_five_card_1")->jokers[1].type, JOKER_TYPE_JOKER);
    TEST_ASSERT_EQ_INT(find("c_fragile_1")->jokers[1].edition, CARD_EDITION_NEGATIVE);
    TEST_ASSERT_EQ_INT(find("c_monolith_1")->jokers[1].edition, CARD_EDITION_NEGATIVE);

    // custom rules carried as data (engine lands later)
    TEST_ASSERT(find("c_rich_1")->chips_dollar_cap);
    TEST_ASSERT_EQ_INT(find("c_xray_1")->flipped_cards, 4);
    TEST_ASSERT_EQ_INT(find("c_luxury_1")->minus_hand_size_per_x_dollar, 5);
    TEST_ASSERT(find("c_non_perishable_1")->all_eternal);
    TEST_ASSERT(find("c_double_nothing_1")->debuff_played_cards);
    TEST_ASSERT_EQ_INT(find("c_typecast_1")->set_eternal_ante, 4);
    TEST_ASSERT_EQ_INT(find("c_typecast_1")->set_joker_slots_ante, 4);
    TEST_ASSERT(find("c_inflation_1")->inflation);
    TEST_ASSERT_EQ_INT(find("c_golden_needle_1")->discard_cost, 1);
}

static struct GameState s_state;

static void t_build_deck(void)
{
    int n;

    challenge_build_full_deck(NULL, &s_state);   // Challenge Deck without a card list: standard 52
    TEST_ASSERT_EQ_INT(s_state.full_deck.card_count, 52);
    TEST_ASSERT_EQ_INT(s_state.all_cards.card_count, 52);
    int seen[4][CARD_RANK_COUNT] = { { 0 } };
    for (int i = 0; i < 52; i++) seen[s_state.full_deck.cards[i]->suit][s_state.full_deck.cards[i]->rank]++;
    n = 0;
    for (int s = 0; s < 4; s++) for (int r = 0; r < CARD_RANK_COUNT; r++) n += seen[s][r] == 1;
    TEST_ASSERT_EQ_INT(n, 52);

    challenge_build_full_deck(find("c_double_nothing_1"), &s_state);
    n = 0;
    for (int i = 0; i < s_state.full_deck.card_count; i++) n += s_state.full_deck.cards[i]->seal == CARD_SEAL_RED;
    TEST_ASSERT_EQ_INT(n, 52);

    challenge_build_full_deck(find("c_medusa_1"), &s_state);
    n = 0;
    for (int i = 0; i < s_state.full_deck.card_count; i++) n += s_state.full_deck.cards[i]->enhancement == CARD_ENHANCEMENT_STONE;
    TEST_ASSERT_EQ_INT(n, 12);   // J, Q, K of each suit

    challenge_build_full_deck(find("c_city_1"), &s_state);
    n = 0;
    for (int i = 0; i < s_state.full_deck.card_count; i++) n += s_state.full_deck.cards[i]->rank >= CARD_RANK_JACK && s_state.full_deck.cards[i]->rank <= CARD_RANK_KING;
    TEST_ASSERT_EQ_INT(s_state.full_deck.card_count, 52);
    TEST_ASSERT_EQ_INT(n, 24);   // two of each face per suit, no 2/3/A

    challenge_build_full_deck(find("c_mad_world_1"), &s_state);
    TEST_ASSERT_EQ_INT(s_state.full_deck.card_count, 32);
    TEST_ASSERT_EQ_INT(s_state.full_deck.cards[0]->rank, CARD_RANK_2);
    TEST_ASSERT_EQ_INT(s_state.full_deck.cards[0]->suit, CARD_SUIT_DIAMONDS);

    challenge_build_full_deck(find("c_fragile_1"), &s_state);
    n = 0;
    for (int i = 0; i < s_state.full_deck.card_count; i++) n += s_state.full_deck.cards[i]->enhancement == CARD_ENHANCEMENT_GLASS;
    TEST_ASSERT_EQ_INT(n, 52);
}

int test_challenges(void)
{
    g_test_failures = 0;
    t_count();
    t_no_reward();
    t_no_reward_specific();
    t_no_extra_hand_money();
    t_no_interest();
    t_no_shop_jokers();
    t_set_seed();
    t_joker_slots();
    t_hands();
    t_discards();
    t_hand_size();
    t_dollars();
    t_consumable_slots();
    t_reroll_cost();
    t_banned();
    t_start_records();
    t_start_details();
    t_build_deck();
    return g_test_failures;
}
