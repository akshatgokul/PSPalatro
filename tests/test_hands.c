// tests/test_hands.c — poker hand evaluation against vanilla semantics.
//
// Regression coverage for the §1.1 fixes:
//   #1 Flush House must not report Flush Five
//   #2 Flush House must outrank Flush (not the other way around)
//   #3 Ace-low straight (A-2-3-4-5) must be detected
// plus Four Fingers / Shortcut / Smeared / Splash / Stone handling.

#include "tests.h"
#include "../src/core/hands.h"

// legacy duplicate-rank helpers shared by the tests

static struct Card g_cards[8];

static void reset_cards(void)
{
    for (int i = 0; i < 8; i++)
    {
        g_cards[i].rank = 0;
        g_cards[i].suit = 0;
        g_cards[i].enhancement = CARD_ENHANCEMENT_NONE;
        g_cards[i].edition = CARD_EDITION_BASE;
        g_cards[i].seal = CARD_SEAL_NONE;
        g_cards[i].extra_chips = 0;
        g_cards[i].selected = false;
    }
}

// ranks: CARD_RANK_* or -1 for stone at that slot
static void make(int count, const int ranks[5], const int suits[5], int enhancement)
{
    reset_cards();
    for (int i = 0; i < count; i++)
    {
        if (ranks[i] < 0)
        {
            g_cards[i].enhancement = CARD_ENHANCEMENT_STONE;
        }
        else
        {
            g_cards[i].rank = (uint8_t)ranks[i];
            g_cards[i].suit = (uint8_t)suits[i];
            if (enhancement >= 0) g_cards[i].enhancement = (uint8_t)enhancement;
        }
    }
}

#define R2 CARD_RANK_2
#define R3 CARD_RANK_3
#define R4 CARD_RANK_4
#define R5 CARD_RANK_5
#define R6 CARD_RANK_6
#define R7 CARD_RANK_7
#define R8 CARD_RANK_8
#define R9 CARD_RANK_9
#define R10 CARD_RANK_10
#define RJ CARD_RANK_JACK
#define RQ CARD_RANK_QUEEN
#define RK CARD_RANK_KING
#define RA CARD_RANK_ACE

#define HEARTS      CARD_SUIT_HEARTS
#define CLUBS       CARD_SUIT_CLUBS
#define DIAMONDS    CARD_SUIT_DIAMONDS
#define SPADES      CARD_SUIT_SPADES

static struct HandEvalFlags no_flags(void)
{
    struct HandEvalFlags flags = { false, false, false, false };
    return flags;
}

static int eval5(const int ranks[5], const int suits[5])
{
    struct HandEval eval;
    struct Card *cards[5] = { &g_cards[0], &g_cards[1], &g_cards[2], &g_cards[3], &g_cards[4] };
    make(5, ranks, suits, CARD_ENHANCEMENT_NONE);
    struct HandEvalFlags flags = no_flags();
    return hands_evaluate(cards, 5, &flags, &eval);
}

static int eval_enh5(const int ranks[5], const int suits[5], int enhancement, struct HandEval *eval)
{
    struct Card *cards[5] = { &g_cards[0], &g_cards[1], &g_cards[2], &g_cards[3], &g_cards[4] };
    make(5, ranks, suits, enhancement);
    struct HandEvalFlags flags = no_flags();
    return hands_evaluate(cards, 5, &flags, eval);
}

int test_hands(void)
{
    g_test_failures = 0;
    struct HandEval eval;

    // ---------- basic hands ----------
    TEST_ASSERT_EQ_INT(eval5((int[5]){R9, R7, R5, R3, R2}, (int[5]){HEARTS, CLUBS, DIAMONDS, SPADES, HEARTS}), GAME_POKER_HAND_HIGH_CARD);

    TEST_ASSERT_EQ_INT(eval5((int[5]){RK, RK, R9, R5, R3}, (int[5]){HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS}), GAME_POKER_HAND_PAIR);

    TEST_ASSERT_EQ_INT(eval5((int[5]){RK, RK, R9, R9, R3}, (int[5]){HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS}), GAME_POKER_HAND_TWO_PAIR);

    TEST_ASSERT_EQ_INT(eval5((int[5]){R9, R9, R9, R5, R3}, (int[5]){HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS}), GAME_POKER_HAND_THREE_OF_A_KIND);

    TEST_ASSERT_EQ_INT(eval5((int[5]){R9, R9, R9, R9, R3}, (int[5]){HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS}), GAME_POKER_HAND_FOUR_OF_A_KIND);

    TEST_ASSERT_EQ_INT(eval5((int[5]){R9, R9, R9, R9, R9}, (int[5]){HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS}), GAME_POKER_HAND_FIVE_OF_A_KIND);

    TEST_ASSERT_EQ_INT(eval5((int[5]){R9, R9, R9, R3, R3}, (int[5]){HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS}), GAME_POKER_HAND_FULL_HOUSE);

    TEST_ASSERT_EQ_INT(eval5((int[5]){R9, R7, R5, R3, R2}, (int[5]){HEARTS, HEARTS, HEARTS, HEARTS, HEARTS}), GAME_POKER_HAND_FLUSH);

    // ---------- straights (bug #3: ace-low) ----------
    TEST_ASSERT_EQ_INT(eval5((int[5]){R5, R4, R3, R2, RA}, (int[5]){HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS}), GAME_POKER_HAND_STRAIGHT);
    TEST_ASSERT_EQ_INT(eval5((int[5]){R10, RJ, RQ, RK, RA}, (int[5]){HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS}), GAME_POKER_HAND_STRAIGHT);
    TEST_ASSERT_EQ_INT(eval5((int[5]){R6, R5, R4, R3, R2}, (int[5]){HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS}), GAME_POKER_HAND_STRAIGHT);
    // duplicate rank inside a straight attempt: only 4 distinct ranks, so
    // without Four Fingers this is a Pair (vanilla needs 5 distinct ids)
    {
        int ranks[5] = { R2, R2, R3, R4, R5 };
        int suits[5] = { HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS };
        TEST_ASSERT_EQ_INT(eval_enh5(ranks, suits, CARD_ENHANCEMENT_NONE, &eval), GAME_POKER_HAND_PAIR);

        // with Four Fingers, 4 distinct consecutive ranks make it a Straight
        // and every played card (including the duplicate) scores
        struct Card *cards[5] = { &g_cards[0], &g_cards[1], &g_cards[2], &g_cards[3], &g_cards[4] };
        struct HandEvalFlags ff = { true, false, false, false };
        int scoring[8];
        int hand = hands_evaluate(cards, 5, &ff, &eval);
        TEST_ASSERT_EQ_INT(hand, GAME_POKER_HAND_STRAIGHT);
        TEST_ASSERT_EQ_INT(hands_get_scoring_cards(&eval, hand, cards, 5, &ff, scoring), 5);
    }
    // not a straight
    TEST_ASSERT_EQ_INT(eval5((int[5]){R2, R3, R4, R5, R7}, (int[5]){HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS}), GAME_POKER_HAND_HIGH_CARD);

    TEST_ASSERT_EQ_INT(eval5((int[5]){R9, R8, R7, R6, R5}, (int[5]){HEARTS, HEARTS, HEARTS, HEARTS, HEARTS}), GAME_POKER_HAND_STRAIGHT_FLUSH);

    // ---------- bug #1: flush house reported as flush five ----------
    // 9-9-9-3-3 all hearts is a Flush House, NOT a Flush Five
    TEST_ASSERT_EQ_INT(eval5((int[5]){R9, R9, R9, R3, R3}, (int[5]){HEARTS, HEARTS, HEARTS, HEARTS, HEARTS}), GAME_POKER_HAND_FLUSH_HOUSE);

    // ---------- bug #2: flush house must outrank flush ----------
    {
        int ranks[5] = { R9, R9, R9, R3, R3 };
        int suits[5] = { HEARTS, HEARTS, HEARTS, HEARTS, HEARTS };
        TEST_ASSERT_EQ_INT(eval_enh5(ranks, suits, CARD_ENHANCEMENT_NONE, &eval), GAME_POKER_HAND_FLUSH_HOUSE);
        TEST_ASSERT(hands_contains_flush(&eval));
    }

    // flush five
    TEST_ASSERT_EQ_INT(eval5((int[5]){R9, R9, R9, R9, R9}, (int[5]){HEARTS, HEARTS, HEARTS, HEARTS, HEARTS}), GAME_POKER_HAND_FLUSH_FIVE);

    // straight flush also fills flush/straight entries (contains semantics)
    {
        int ranks[5] = { R5, R4, R3, R2, RA };
        int suits[5] = { SPADES, SPADES, SPADES, SPADES, SPADES };
        TEST_ASSERT_EQ_INT(eval_enh5(ranks, suits, CARD_ENHANCEMENT_NONE, &eval), GAME_POKER_HAND_STRAIGHT_FLUSH);
        TEST_ASSERT(hands_contains_flush(&eval));
        TEST_ASSERT(hands_contains_straight(&eval));
    }

    // ---------- back-fill contains semantics ----------
    {
        int ranks[5] = { R9, R9, R9, R9, R2 };
        int suits[5] = { HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS };
        eval_enh5(ranks, suits, CARD_ENHANCEMENT_NONE, &eval);
        TEST_ASSERT(hands_contains_four_of_a_kind(&eval));
        TEST_ASSERT(hands_contains_three_of_a_kind(&eval));
        TEST_ASSERT(hands_contains_pair(&eval));
        TEST_ASSERT(!hands_contains_two_pair(&eval));
    }
    // a triple contains a pair; two pair needs exactly two pairs
    {
        int ranks[5] = { R9, R9, R9, R2, R3 };
        int suits[5] = { HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS };
        eval_enh5(ranks, suits, CARD_ENHANCEMENT_NONE, &eval);
        TEST_ASSERT(!hands_contains_two_pair(&eval));
        TEST_ASSERT(hands_contains_pair(&eval));
    }
    // full house: exactly one pair group + triple -> two_pair false
    {
        int ranks[5] = { R9, R9, R9, R3, R3 };
        int suits[5] = { HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS };
        eval_enh5(ranks, suits, CARD_ENHANCEMENT_NONE, &eval);
        TEST_ASSERT(!hands_contains_two_pair(&eval));
    }

    // ---------- Four Fingers ----------
    {
        struct HandEvalFlags flags = { true, false, false, false };
        struct Card *cards[5] = { &g_cards[0], &g_cards[1], &g_cards[2], &g_cards[3], &g_cards[4] };

        // 4 hearts + 1 spade = flush with Four Fingers
        make(5, (int[5]){R2, R4, R6, R8, R10}, (int[5]){HEARTS, HEARTS, HEARTS, HEARTS, SPADES}, CARD_ENHANCEMENT_NONE);
        TEST_ASSERT_EQ_INT(hands_evaluate(cards, 5, &flags, &eval), GAME_POKER_HAND_FLUSH);

        // 4 consecutive + 1 gap card = straight with Four Fingers
        make(5, (int[5]){R2, R3, R4, R5, RK}, (int[5]){HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS}, CARD_ENHANCEMENT_NONE);
        TEST_ASSERT_EQ_INT(hands_evaluate(cards, 5, &flags, &eval), GAME_POKER_HAND_STRAIGHT);

        // 4-card straight flush with an off-suit 5th card
        make(5, (int[5]){R2, R3, R4, R5, R7}, (int[5]){HEARTS, HEARTS, HEARTS, HEARTS, SPADES}, CARD_ENHANCEMENT_NONE);
        int hand = hands_evaluate(cards, 5, &flags, &eval);
        TEST_ASSERT_EQ_INT(hand, GAME_POKER_HAND_STRAIGHT_FLUSH);
        // the straight scan stops at the first gap after reaching 4 in a row,
        // so only the 4 suited cards score (vanilla behavior)
        int scoring[8];
        TEST_ASSERT_EQ_INT(hands_get_scoring_cards(&eval, hand, cards, 5, &flags, scoring), 4);
    }
    // without Four Fingers none of those match
    {
        struct HandEvalFlags flags = no_flags();
        struct Card *cards[5] = { &g_cards[0], &g_cards[1], &g_cards[2], &g_cards[3], &g_cards[4] };
        make(5, (int[5]){R2, R4, R6, R8, R10}, (int[5]){HEARTS, HEARTS, HEARTS, HEARTS, SPADES}, CARD_ENHANCEMENT_NONE);
        TEST_ASSERT_EQ_INT(hands_evaluate(cards, 5, &flags, &eval), GAME_POKER_HAND_HIGH_CARD);
    }

    // ---------- Shortcut ----------
    {
        struct HandEvalFlags flags = { false, true, false, false };
        struct Card *cards[5] = { &g_cards[0], &g_cards[1], &g_cards[2], &g_cards[3], &g_cards[4] };

        // gaps are skipped one at a time: any number of isolated gaps works
        // (a present rank resets the skip), but two CONSECUTIVE missing ranks
        // break the run — vanilla's exact shortcut semantics
        make(5, (int[5]){R2, R3, R5, R7, R8}, (int[5]){HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS}, CARD_ENHANCEMENT_NONE);
        TEST_ASSERT_EQ_INT(hands_evaluate(cards, 5, &flags, &eval), GAME_POKER_HAND_STRAIGHT);

        make(5, (int[5]){R3, R4, R5, R7, R8}, (int[5]){HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS}, CARD_ENHANCEMENT_NONE);
        TEST_ASSERT_EQ_INT(hands_evaluate(cards, 5, &flags, &eval), GAME_POKER_HAND_STRAIGHT);

        // consecutive missing ranks (4,5,6): not a straight
        make(5, (int[5]){R2, R3, R7, R8, R9}, (int[5]){HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS}, CARD_ENHANCEMENT_NONE);
        TEST_ASSERT_EQ_INT(hands_evaluate(cards, 5, &flags, &eval), GAME_POKER_HAND_HIGH_CARD);
    }

    // ---------- Smeared ----------
    {
        struct HandEvalFlags flags = { false, false, true, false };
        struct Card *cards[5] = { &g_cards[0], &g_cards[1], &g_cards[2], &g_cards[3], &g_cards[4] };

        // hearts + diamonds count together
        make(5, (int[5]){R2, R4, R6, R8, R10}, (int[5]){HEARTS, DIAMONDS, HEARTS, DIAMONDS, HEARTS}, CARD_ENHANCEMENT_NONE);
        TEST_ASSERT_EQ_INT(hands_evaluate(cards, 5, &flags, &eval), GAME_POKER_HAND_FLUSH);
    }

    // ---------- Wild cards ----------
    {
        struct HandEvalFlags flags = no_flags();
        struct Card *cards[5] = { &g_cards[0], &g_cards[1], &g_cards[2], &g_cards[3], &g_cards[4] };
        make(5, (int[5]){R2, R4, R6, R8, R10}, (int[5]){HEARTS, HEARTS, HEARTS, HEARTS, SPADES}, CARD_ENHANCEMENT_NONE);
        g_cards[4].enhancement = CARD_ENHANCEMENT_WILD;
        TEST_ASSERT_EQ_INT(hands_evaluate(cards, 5, &flags, &eval), GAME_POKER_HAND_FLUSH);
    }

    // ---------- Stone cards ----------
    {
        struct HandEvalFlags flags = no_flags();
        struct Card *cards[5] = { &g_cards[0], &g_cards[1], &g_cards[2], &g_cards[3], &g_cards[4] };
        int scoring[8];

        // stone never completes a flush
        make(5, (int[5]){R2, R4, R6, R8, -1}, (int[5]){HEARTS, HEARTS, HEARTS, HEARTS, HEARTS}, CARD_ENHANCEMENT_NONE);
        TEST_ASSERT_EQ_INT(hands_evaluate(cards, 5, &flags, &eval), GAME_POKER_HAND_HIGH_CARD);

        // stone in a pair hand: pair scores, stone is appended (always scores)
        make(5, (int[5]){R9, R9, R5, R3, -1}, (int[5]){HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS}, CARD_ENHANCEMENT_NONE);
        int hand = hands_evaluate(cards, 5, &flags, &eval);
        TEST_ASSERT_EQ_INT(hand, GAME_POKER_HAND_PAIR);
        TEST_ASSERT_EQ_INT(hands_get_scoring_cards(&eval, hand, cards, 5, &flags, scoring), 3);

        // all stones: high card, everything scores
        make(5, (int[5]){-1, -1, -1, -1, -1}, (int[5]){HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS}, CARD_ENHANCEMENT_NONE);
        hand = hands_evaluate(cards, 5, &flags, &eval);
        TEST_ASSERT_EQ_INT(hand, GAME_POKER_HAND_HIGH_CARD);
        TEST_ASSERT_EQ_INT(hands_get_scoring_cards(&eval, hand, cards, 5, &flags, scoring), 5);

        // stone never breaks four of a kind scoring
        make(5, (int[5]){R9, R9, R9, R9, -1}, (int[5]){HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS}, CARD_ENHANCEMENT_NONE);
        hand = hands_evaluate(cards, 5, &flags, &eval);
        TEST_ASSERT_EQ_INT(hand, GAME_POKER_HAND_FOUR_OF_A_KIND);
        TEST_ASSERT_EQ_INT(hands_get_scoring_cards(&eval, hand, cards, 5, &flags, scoring), 5);
    }

    // ---------- Splash ----------
    {
        struct HandEvalFlags flags = { false, false, false, true };
        struct Card *cards[5] = { &g_cards[0], &g_cards[1], &g_cards[2], &g_cards[3], &g_cards[4] };
        int scoring[8];

        make(5, (int[5]){R2, R9, R5, RK, R3}, (int[5]){HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS}, CARD_ENHANCEMENT_NONE);
        int hand = hands_evaluate(cards, 5, &flags, &eval);
        TEST_ASSERT_EQ_INT(hands_get_scoring_cards(&eval, hand, cards, 5, &flags, scoring), 5);
    }

    // ---------- scoring-card counts ----------
    {
        struct HandEvalFlags flags = no_flags();
        struct Card *cards[5] = { &g_cards[0], &g_cards[1], &g_cards[2], &g_cards[3], &g_cards[4] };
        int scoring[8];

        make(5, (int[5]){R9, R9, R5, R3, R2}, (int[5]){HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS}, CARD_ENHANCEMENT_NONE);
        int pair_hand = hands_evaluate(cards, 5, &flags, &eval);
        TEST_ASSERT_EQ_INT(pair_hand, GAME_POKER_HAND_PAIR);
        TEST_ASSERT_EQ_INT(hands_get_scoring_cards(&eval, pair_hand, cards, 5, &flags, scoring), 2);

        make(5, (int[5]){R9, R9, R9, R9, R2}, (int[5]){HEARTS, SPADES, CLUBS, DIAMONDS, HEARTS}, CARD_ENHANCEMENT_NONE);
        int hand = hands_evaluate(cards, 5, &flags, &eval);
        TEST_ASSERT_EQ_INT(hand, GAME_POKER_HAND_FOUR_OF_A_KIND);
        TEST_ASSERT_EQ_INT(hands_get_scoring_cards(&eval, hand, cards, 5, &flags, scoring), 4);
    }

    // ---------- fewer than 5 cards ----------
    {
        struct Card *cards[4] = { &g_cards[0], &g_cards[1], &g_cards[2], &g_cards[3] };
        struct HandEvalFlags flags = no_flags();
        reset_cards();
        g_cards[0].rank = R9; g_cards[0].suit = HEARTS;
        g_cards[1].rank = R9; g_cards[1].suit = SPADES;
        g_cards[2].rank = R5; g_cards[2].suit = CLUBS;
        g_cards[3].rank = R3; g_cards[3].suit = DIAMONDS;
        TEST_ASSERT_EQ_INT(hands_evaluate(cards, 4, &flags, &eval), GAME_POKER_HAND_PAIR);

        reset_cards();
        g_cards[0].rank = R9; g_cards[0].suit = HEARTS;
        TEST_ASSERT_EQ_INT(hands_evaluate(cards, 1, &flags, &eval), GAME_POKER_HAND_HIGH_CARD);
    }

    if (g_test_failures == 0) printf("test_hands: OK\n");
    return g_test_failures;
}
