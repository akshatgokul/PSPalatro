#pragma once

// core/hands.h — vanilla-exact poker hand evaluation (pure, host-testable).
//
// Ported from Balatro's evaluate_poker_hand (functions/misc_functions.lua):
//  - detection order & back-fills replicate vanilla exactly
//  - flush: needs 5 cards of a suit (4 with Four Fingers); Wild matches any
//    suit; Smeared groups Hearts+Diamonds and Spades+Clubs; Stones never match
//  - straight: 5 consecutive ranks (4 with Four Fingers), Ace low (A2345) and
//    high (TJQKA); Shortcut allows one skipped rank
//  - X-of-a-kind matches are exact (a triple is not a pair); lower hands are
//    back-filled from higher ones like vanilla
//  - Stone cards have no rank/suit and never match, but always score

#include "state.h"

#define HANDS_MAX_CARDS 5

struct HandEvalFlags
{
    bool four_fingers;   // flush/straight need only 4 cards
    bool shortcut;       // one gap allowed in straights
    bool smeared;        // Hearts+Diamonds same suit, Spades+Clubs same suit
    bool splash;         // all played cards score
};

struct HandMatch
{
    int cards[HANDS_MAX_CARDS];   // indexes into the evaluated card array
    int count;
};

struct HandEval
{
    struct HandMatch flush_five, flush_house, five_of_a_kind, straight_flush,
                     four_of_a_kind, full_house, flush, straight,
                     three_of_a_kind, two_pair, pair, high_card;
};

// Evaluate a played hand. Returns the best GAME_POKER_HAND_* (NONE if no
// cards) and fills every match in `out`.
int hands_evaluate(struct Card *cards[], int card_count, const struct HandEvalFlags *flags, struct HandEval *out);

// Scoring-card selection: the best hand's cards plus any Stone cards not
// already included ("pure bonus cards"); with splash, every played card.
// Returns the scoring-card count and fills scoring_cards[] with indexes.
int hands_get_scoring_cards(const struct HandEval *eval, int best_hand,
                            struct Card *cards[], int card_count,
                            const struct HandEvalFlags *flags, int scoring_cards[]);

// "Contains" predicates with vanilla back-fill semantics.
bool hands_contains_flush(const struct HandEval *eval);
bool hands_contains_straight(const struct HandEval *eval);
bool hands_contains_pair(const struct HandEval *eval);
bool hands_contains_three_of_a_kind(const struct HandEval *eval);
bool hands_contains_four_of_a_kind(const struct HandEval *eval);
bool hands_contains_two_pair(const struct HandEval *eval);

// Suit matching used for flush detection (vanilla Card:is_suit flush_calc):
// Stone never matches; Wild matches everything; Smeared groups red/black.
bool hands_card_is_suit(const struct Card *card, int suit, bool smeared);

// Two cards share a rank (Stones have no rank).
bool hands_same_rank(const struct Card *card1, const struct Card *card2);
