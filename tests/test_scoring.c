// tests/test_scoring.c — unified per-card retrigger model (plan 3.1).
//
// Vanilla rules:
//   repeats = 1 + red seal + Hack (played 2/3/4/5) + Dusk (final hand)
//           + Sock and Buskin (face) + Hanging Chad (first card, 2 extra each)
//           + Seltzer (active)
//   held:    repeats = 1 + red seal + Mime

#include "tests.h"
#include "../src/core/scoring.h"

static struct Card make_card(int rank, int suit, int enhancement, int seal, bool face_flag)
{
    struct Card c;
    memset(&c, 0, sizeof(c));
    c.rank = (uint8_t)rank;
    c.suit = (uint8_t)suit;
    c.enhancement = (uint8_t)enhancement;
    c.seal = (uint8_t)seal;
    (void)face_flag;
    return c;
}

static struct RetriggerSources no_sources(void)
{
    struct RetriggerSources s = { 0, 0, 0, 0, 0, 0 };
    return s;
}

int test_scoring(void)
{
    g_test_failures = 0;

    struct RetriggerSources src;

    // ---------- base: every scoring card triggers once ----------
    {
        struct Card c = make_card(CARD_RANK_7, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, CARD_SEAL_NONE, false);
        src = no_sources();
        TEST_ASSERT_EQ_INT(scoring_played_card_repeats(&c, false, false, false, &src), 1);
    }

    // ---------- red seal on played cards ----------
    {
        struct Card c = make_card(CARD_RANK_7, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, CARD_SEAL_RED, false);
        src = no_sources();
        TEST_ASSERT_EQ_INT(scoring_played_card_repeats(&c, false, false, false, &src), 2);
    }

    // ---------- Hack: 2/3/4/5 only ----------
    {
        src = no_sources();
        src.hack = 1;
        struct Card two   = make_card(CARD_RANK_2, 0, CARD_ENHANCEMENT_NONE, CARD_SEAL_NONE, false);
        struct Card five  = make_card(CARD_RANK_5, 0, CARD_ENHANCEMENT_NONE, CARD_SEAL_NONE, false);
        struct Card six   = make_card(CARD_RANK_6, 0, CARD_ENHANCEMENT_NONE, CARD_SEAL_NONE, false);
        struct Card stone = make_card(CARD_RANK_2, 0, CARD_ENHANCEMENT_STONE, CARD_SEAL_NONE, false);
        TEST_ASSERT_EQ_INT(scoring_played_card_repeats(&two, false, false, false, &src), 2);
        TEST_ASSERT_EQ_INT(scoring_played_card_repeats(&five, false, false, false, &src), 2);
        TEST_ASSERT_EQ_INT(scoring_played_card_repeats(&six, false, false, false, &src), 1);
        TEST_ASSERT_EQ_INT(scoring_played_card_repeats(&stone, false, false, false, &src), 1);
        // two Hacks stack
        src.hack = 2;
        TEST_ASSERT_EQ_INT(scoring_played_card_repeats(&two, false, false, false, &src), 3);
    }

    // ---------- Dusk: final hand only ----------
    {
        src = no_sources();
        src.dusk = 1;
        struct Card c = make_card(CARD_RANK_9, 0, CARD_ENHANCEMENT_NONE, CARD_SEAL_NONE, false);
        TEST_ASSERT_EQ_INT(scoring_played_card_repeats(&c, false, true, false, &src), 2);
        TEST_ASSERT_EQ_INT(scoring_played_card_repeats(&c, false, false, false, &src), 1);
    }

    // ---------- Sock and Buskin: face cards only ----------
    {
        src = no_sources();
        src.sock_and_buskin = 1;
        struct Card c = make_card(CARD_RANK_QUEEN, 0, CARD_ENHANCEMENT_NONE, CARD_SEAL_NONE, false);
        TEST_ASSERT_EQ_INT(scoring_played_card_repeats(&c, false, false, true, &src), 2);
        TEST_ASSERT_EQ_INT(scoring_played_card_repeats(&c, false, false, false, &src), 1);
    }

    // ---------- Hanging Chad: first scoring card, 1 extra each (balatro_src/game.lua:488) ----------
    {
        src = no_sources();
        src.hanging_chad = 1;
        struct Card c = make_card(CARD_RANK_9, 0, CARD_ENHANCEMENT_NONE, CARD_SEAL_NONE, false);
        TEST_ASSERT_EQ_INT(scoring_played_card_repeats(&c, true, false, false, &src), 3);
        TEST_ASSERT_EQ_INT(scoring_played_card_repeats(&c, false, false, false, &src), 1);
        // two Chads: 4 extra (1.0.1f retriggers twice each)
        src.hanging_chad = 2;
        TEST_ASSERT_EQ_INT(scoring_played_card_repeats(&c, true, false, false, &src), 5);
    }

    // ---------- Seltzer: while active ----------
    {
        src = no_sources();
        src.seltzer_active = 1;
        struct Card c = make_card(CARD_RANK_3, 0, CARD_ENHANCEMENT_NONE, CARD_SEAL_NONE, false);
        TEST_ASSERT_EQ_INT(scoring_played_card_repeats(&c, false, false, false, &src), 2);
    }

    // ---------- everything at once ----------
    {
        // red-sealed 4 of Diamonds, first scoring card, final hand, face
        struct Card c = make_card(CARD_RANK_4, CARD_SUIT_DIAMONDS, CARD_ENHANCEMENT_NONE, CARD_SEAL_RED, true);
        src = no_sources();
        src.hack = 1;              // +1 (rank 4)
        src.dusk = 1;              // +1 (final hand)
        src.sock_and_buskin = 1;   // +1 (face)
        src.hanging_chad = 1;      // +2 (first card, 1.0.1f)
        src.seltzer_active = 1;    // +1
        // 1 + red(1) + hack(1) + dusk(1) + sock(1) + chad(2) + seltzer(1) = 8
        TEST_ASSERT_EQ_INT(scoring_played_card_repeats(&c, true, true, true, &src), 8);
    }

    // ---------- held in hand ----------
    {
        struct Card steel = make_card(CARD_RANK_5, 0, CARD_ENHANCEMENT_STEEL, CARD_SEAL_NONE, false);
        src = no_sources();
        TEST_ASSERT_EQ_INT(scoring_held_card_repeats(&steel, &src), 1);

        src.mime = 1;
        TEST_ASSERT_EQ_INT(scoring_held_card_repeats(&steel, &src), 2);

        struct Card red_sealed = make_card(CARD_RANK_5, 0, CARD_ENHANCEMENT_STEEL, CARD_SEAL_RED, false);
        TEST_ASSERT_EQ_INT(scoring_held_card_repeats(&red_sealed, &src), 3);   // red + mime

        // two Mimes + red seal
        src.mime = 2;
        TEST_ASSERT_EQ_INT(scoring_held_card_repeats(&red_sealed, &src), 4);
    }

    if (g_test_failures == 0) printf("test_scoring: OK\n");
    return g_test_failures;
}
