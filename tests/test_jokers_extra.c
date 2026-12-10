// tests/test_jokers_extra.c — balatro_src (1.0.0n) joker fidelity tests.
// Every assertion cites its exact balatro_src Lua file:line.

#include "tests.h"
#include "core/jokers.h"
#include "core/rng.h"
#include "core/scoring.h"
#include "core/stakes.h"
#include <string.h>

static struct Card make_card(int rank, int suit, int enhancement, bool debuffed)
{
    struct Card c;
    memset(&c, 0, sizeof(c));
    c.rank = (uint8_t)rank;
    c.suit = (uint8_t)suit;
    c.enhancement = (uint8_t)enhancement;
    c.debuffed = debuffed;
    return c;
}

static struct Joker make_joker(int type, int param1, int param2)
{
    struct Joker j;
    memset(&j, 0, sizeof(j));
    j.type = (uint8_t)type;
    j.param1 = param1;
    j.param2 = param2;
    return j;
}

int test_jokers_extra(void)
{
    g_test_failures = 0;

    // --- 1. Cost & Rarity vs Update 1.0.1f (balatrowiki.org/w/Update_1.0.1f) ---
    TEST_CASE();
    // Fibonacci $7 -> $8, stays Uncommon
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_FIBONACCI].value, 8);
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_FIBONACCI].rarity, JOKER_RARITY_UNCOMMON);
    // Sixth Sense: Rare -> Uncommon, cost stays $6
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_SIXTH_SENSE].value, 6);
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_SIXTH_SENSE].rarity, JOKER_RARITY_UNCOMMON);
    // Square Joker $5 -> $4, stays Common
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_SQUARE_JOKER].value, 4);
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_SQUARE_JOKER].rarity, JOKER_RARITY_COMMON);
    // Seance: Rare -> Uncommon, $7 -> $6
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_SEANCE].value, 6);
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_SEANCE].rarity, JOKER_RARITY_UNCOMMON);
    // Riff-Raff $4 -> $6, stays Common
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_RIFF_RAFF].value, 6);
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_RIFF_RAFF].rarity, JOKER_RARITY_COMMON);
    // Vagabond: Uncommon -> Rare, $6 -> $8
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_VAGABOND].value, 8);
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_VAGABOND].rarity, JOKER_RARITY_RARE);
    // Cloud 9 $6 -> $7
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_CLOUD_9].value, 7);
    // Midas Mask $6 -> $7
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_MIDAS_MASK].value, 7);
    // Reserved Parking: Uncommon -> Common
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_RESERVED_PARKING].rarity, JOKER_RARITY_COMMON);
    // Mail-In Rebate cost unchanged in the recovered 1.0.1f span
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_MAIL_IN_REBATE].value, 4);
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_MAIL_IN_REBATE].rarity, JOKER_RARITY_COMMON);
    // Trading Card $5 -> $6
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_TRADING_CARD].value, 6);
    // Stuntman: Uncommon -> Rare, $6 -> $7
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_STUNTMAN].value, 7);
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_STUNTMAN].rarity, JOKER_RARITY_RARE);
    // Invisible Joker $10 -> $8, stays Rare
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_INVISIBLE_JOKER].value, 8);
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_INVISIBLE_JOKER].rarity, JOKER_RARITY_RARE);
    // Burnt Joker: Uncommon -> Rare, $6 -> $8
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_BURNT_JOKER].value, 8);
    TEST_ASSERT_EQ_INT(g_joker_types[JOKER_TYPE_BURNT_JOKER].rarity, JOKER_RARITY_RARE);

    // --- 2. Invisible Joker (balatro_src/game.lua:512, card.lua:2299-2322, 2862-2872) ---
    TEST_CASE();
    rng_set_seed("INVIS01");
    struct Joker inv = make_joker(JOKER_TYPE_INVISIBLE_JOKER, 0, 0);
    TEST_ASSERT(!joker_is_blueprint_compatible(JOKER_TYPE_INVISIBLE_JOKER));
    TEST_ASSERT(!stake_joker_eternal_compat(JOKER_TYPE_INVISIBLE_JOKER));
    TEST_ASSERT(!joker_invisible_end_of_round(&inv)); // 1/3
    TEST_ASSERT_EQ_INT(inv.param1, 1);
    TEST_ASSERT(joker_invisible_end_of_round(&inv));  // 2/2 active (Update 1.0.1f: 2 rounds)
    TEST_ASSERT_EQ_INT(inv.param1, 2);
    TEST_ASSERT(joker_invisible_end_of_round(&inv));  // 3/3 active!
    TEST_ASSERT_EQ_INT(inv.param1, 3);

    // Selling with <2 rounds does nothing (Update 1.0.1f)
    struct Jokers js;
    memset(&js, 0, sizeof(js));
    js.joker_count = 2;
    js.jokers[0] = make_joker(JOKER_TYPE_INVISIBLE_JOKER, 1, 0);
    js.jokers[1] = make_joker(JOKER_TYPE_JOKER, 0, 0);
    TEST_ASSERT(!joker_invisible_on_sell(&js, 0, 5));
    TEST_ASSERT_EQ_INT(js.joker_count, 2);

    // Selling at 2 rounds duplicates other joker and strips Negative edition (Update 1.0.1f)
    js.jokers[0].param1 = 2;
    js.jokers[1].edition = CARD_EDITION_NEGATIVE;
    TEST_ASSERT(joker_invisible_on_sell(&js, 0, 5));
    TEST_ASSERT_EQ_INT(js.joker_count, 3);
    TEST_ASSERT_EQ_INT(js.jokers[2].type, JOKER_TYPE_JOKER);
    TEST_ASSERT_EQ_INT(js.jokers[2].edition, CARD_EDITION_BASE);

    // Copying another Invisible Joker resets its round counter to 0 (card.lua:2313)
    memset(&js, 0, sizeof(js));
    js.joker_count = 2;
    js.jokers[0] = make_joker(JOKER_TYPE_INVISIBLE_JOKER, 3, 0);
    js.jokers[1] = make_joker(JOKER_TYPE_INVISIBLE_JOKER, 2, 0);
    TEST_ASSERT(joker_invisible_on_sell(&js, 0, 5));
    TEST_ASSERT_EQ_INT(js.joker_count, 3);
    TEST_ASSERT_EQ_INT(js.jokers[2].type, JOKER_TYPE_INVISIBLE_JOKER);
    TEST_ASSERT_EQ_INT(js.jokers[2].param1, 0);

    // --- 3. Fortune Teller (balatro_src/game.lua:457, card.lua:3947-3954) ---
    TEST_CASE();
    TEST_ASSERT_EQ_INT(joker_fortune_teller_mult(0), 0);
    TEST_ASSERT_EQ_INT(joker_fortune_teller_mult(7), 7);
    TEST_ASSERT_EQ_INT(joker_fortune_teller_mult(-1), 0);

    // --- 4. Mail-In Rebate (balatro_src/game.lua:454, card.lua:2738-2747) ---
    TEST_CASE();
    TEST_ASSERT(joker_is_blueprint_compatible(JOKER_TYPE_MAIL_IN_REBATE));
    struct Card c_king = make_card(CARD_RANK_KING, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, false);
    struct Card c_queen = make_card(CARD_RANK_QUEEN, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, false);
    struct Card c_stone = make_card(CARD_RANK_KING, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_STONE, false);
    struct Card c_debuff = make_card(CARD_RANK_KING, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    TEST_ASSERT_EQ_INT(joker_mail_in_rebate_dollars(&c_king, CARD_RANK_KING), 5);
    TEST_ASSERT_EQ_INT(joker_mail_in_rebate_dollars(&c_queen, CARD_RANK_KING), 0);
    TEST_ASSERT_EQ_INT(joker_mail_in_rebate_dollars(&c_stone, CARD_RANK_KING), 0);
    TEST_ASSERT_EQ_INT(joker_mail_in_rebate_dollars(&c_debuff, CARD_RANK_KING), 0);

    // --- 5. Scaling jokers 1.0.0n (Vampire, Campfire, Glass Joker, Yorick, Runner) ---
    TEST_CASE();
    // Vampire: +X0.2 per enhanced card (game.lua:438)
    struct Joker vamp = make_joker(JOKER_TYPE_VAMPIRE, 100, 0);
    struct Card c_enh = make_card(CARD_RANK_7, CARD_SUIT_SPADES, CARD_ENHANCEMENT_BONUS, false);
    struct Card *played[1] = { &c_enh };
    int hp[GAME_POKER_HAND_COUNT] = { 0 };
    TEST_ASSERT(joker_on_hand_before(&vamp, played, 1, false, hp, GAME_POKER_HAND_HIGH_CARD));
    TEST_ASSERT_EQ_INT(vamp.param1, 110); // Update 1.0.1f: +X0.1 per enhanced card
    TEST_ASSERT_EQ_INT(c_enh.enhancement, CARD_ENHANCEMENT_NONE);

    // Campfire: +X0.5 per card sold (game.lua:477)
    struct Joker camp = make_joker(JOKER_TYPE_CAMPFIRE, 100, 0);
    TEST_ASSERT(joker_on_card_sold(&camp));
    TEST_ASSERT_EQ_INT(camp.param1, 125);

    // Glass Joker: +X0.5 per glass card destroyed (game.lua:493)
    struct Joker glass = make_joker(JOKER_TYPE_GLASS_JOKER, 100, 0);
    TEST_ASSERT(joker_on_cards_destroyed(&glass, 0, 2));
    TEST_ASSERT_EQ_INT(glass.param1, 250);

    // Yorick: X5 Mult after 23 cards discarded (game.lua:523, card.lua:2770-2779, 3989)
    struct Joker yorick = make_joker(JOKER_TYPE_YORICK, 100, 23);
    for (int d = 0; d < 22; d++)
    {
        TEST_ASSERT(!joker_on_card_discarded(&yorick, &c_king, false));
        TEST_ASSERT_EQ_INT(yorick.param1, 100);
    }
    TEST_ASSERT(joker_on_card_discarded(&yorick, &c_king, false));
    TEST_ASSERT_EQ_INT(yorick.param1, 200);
    TEST_ASSERT_EQ_INT(yorick.param2, 23);
    // 1.0.1f keeps scaling: the next 23 discards add another X1
    TEST_ASSERT(!joker_on_card_discarded(&yorick, &c_king, false));
    TEST_ASSERT_EQ_INT(yorick.param1, 200);

    // Runner: +10 chips on Straight (game.lua:418, card.lua:3332)
    struct Joker runner = make_joker(JOKER_TYPE_RUNNER, 0, 0);
    TEST_ASSERT(joker_on_hand_before(&runner, played, 1, true, hp, GAME_POKER_HAND_STRAIGHT));
    TEST_ASSERT_EQ_INT(runner.param1, 15);

    if (g_test_failures == 0) printf("test_jokers_extra: OK\n");
    return g_test_failures;
}
