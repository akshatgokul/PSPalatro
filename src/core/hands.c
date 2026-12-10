#include "hands.h"

// core/hands.c — see hands.h for the vanilla semantics being replicated.

static void match_clear(struct HandMatch *match)
{
    match->count = 0;
}

static void match_add(struct HandMatch *match, int index)
{
    if (match->count >= HANDS_MAX_CARDS) return;
    match->cards[match->count++] = index;
}

static bool match_filled(const struct HandMatch *match)
{
    return match->count > 0;
}

bool hands_card_is_suit(const struct Card *card, int suit, bool smeared)
{
    if (card->enhancement == CARD_ENHANCEMENT_STONE) return false;
    if (card->enhancement == CARD_ENHANCEMENT_WILD) return true;

    if (smeared)
    {
        bool card_red = (card->suit == CARD_SUIT_HEARTS || card->suit == CARD_SUIT_DIAMONDS);
        bool suit_red = (suit == CARD_SUIT_HEARTS || suit == CARD_SUIT_DIAMONDS);
        if (card_red == suit_red) return true;
    }

    return card->suit == suit;
}

bool hands_same_rank(const struct Card *card1, const struct Card *card2)
{
    if (card1->enhancement == CARD_ENHANCEMENT_STONE || card2->enhancement == CARD_ENHANCEMENT_STONE) return false;

    return card1->rank == card2->rank;
}

// Vanilla get_flush: at most 5 played cards; >= `need` cards of one suit.
static void eval_flush(struct Card *cards[], int card_count, const struct HandEvalFlags *flags, struct HandMatch *out)
{
    int need = 5 - (flags->four_fingers ? 1 : 0);
    match_clear(out);

    if (card_count > 5 || card_count < need) return;

    // vanilla checks suits in this order
    static const int suit_order[4] = { CARD_SUIT_SPADES, CARD_SUIT_HEARTS, CARD_SUIT_CLUBS, CARD_SUIT_DIAMONDS };

    for (int s = 0; s < 4; s++)
    {
        struct HandMatch t;
        match_clear(&t);

        for (int i = 0; i < card_count; i++)
        {
            if (hands_card_is_suit(cards[i], suit_order[s], flags->smeared))
            {
                match_add(&t, i);
            }
        }

        if (t.count >= need)
        {
            *out = t;
            return;
        }
    }
}

// Vanilla get_straight: rank buckets walked as A(high), 2..K, A again, with
// one skipped rank allowed by Shortcut; `need` consecutive ranks required.
static void eval_straight(struct Card *cards[], int card_count, const struct HandEvalFlags *flags, struct HandMatch *out)
{
    int need = 5 - (flags->four_fingers ? 1 : 0);
    match_clear(out);

    if (card_count > 5 || card_count < need) return;

    // Bucket by vanilla card id: 2..10, J=11, Q=12, K=13, A=14.
    // Stone cards have no id and never participate.
    int ids[15][HANDS_MAX_CARDS];
    int id_count[15];
    for (int id = 0; id < 15; id++) id_count[id] = 0;

    for (int i = 0; i < card_count; i++)
    {
        if (cards[i]->enhancement == CARD_ENHANCEMENT_STONE) continue;

        int id = cards[i]->rank + 2;   // CARD_RANK_2 (0) -> 2 ... CARD_RANK_ACE (12) -> 14
        if (id < 2 || id > 14) continue;

        ids[id][id_count[id]++] = i;
    }

    struct HandMatch t;
    match_clear(&t);

    int straight_length = 0;
    bool straight = false;
    bool skipped_rank = false;

    for (int j = 1; j <= 14; j++)
    {
        int id = (j == 1) ? 14 : j;
        if (id_count[id] > 0)
        {
            straight_length++;
            skipped_rank = false;
            for (int k = 0; k < id_count[id]; k++)
            {
                match_add(&t, ids[id][k]);
            }
        }
        else if (flags->shortcut && !skipped_rank && j != 14)
        {
            skipped_rank = true;
        }
        else
        {
            straight_length = 0;
            skipped_rank = false;
            if (!straight) match_clear(&t);
            if (straight) break;
        }

        if (straight_length >= need) straight = true;
    }

    if (!straight) return;

    *out = t;
}

// Exact-N-of-a-kind groups per vanilla get_X_same: a rank whose total card
// count is exactly `num`. Groups are returned highest rank first.
#define X_SAME_MAX_GROUPS 3
struct XSameGroups
{
    int count;
    struct HandMatch groups[X_SAME_MAX_GROUPS];
};

static void eval_x_same(struct Card *cards[], int card_count, int num, struct XSameGroups *out)
{
    out->count = 0;

    int ids[15][HANDS_MAX_CARDS];
    int id_count[15];
    for (int id = 0; id < 15; id++) id_count[id] = 0;

    for (int i = 0; i < card_count; i++)
    {
        if (cards[i]->enhancement == CARD_ENHANCEMENT_STONE) continue;

        int id = cards[i]->rank + 2;
        if (id < 2 || id > 14) continue;

        ids[id][id_count[id]++] = i;
    }

    // vanilla builds the group list from the highest id down
    for (int id = 14; id >= 2; id--)
    {
        if (id_count[id] == num)
        {
            struct HandMatch group;
            match_clear(&group);
            for (int k = 0; k < id_count[id]; k++)
            {
                match_add(&group, ids[id][k]);
            }

            if (out->count < X_SAME_MAX_GROUPS)
            {
                out->groups[out->count++] = group;
            }
        }
    }
}

// Vanilla get_highest: the highest-rank card (Stones are always lowest).
static void eval_highest(struct Card *cards[], int card_count, struct HandMatch *out)
{
    match_clear(out);
    if (card_count == 0) return;

    int best = -1;
    for (int i = 0; i < card_count; i++)
    {
        if (cards[i]->enhancement == CARD_ENHANCEMENT_STONE) continue;

        if (best == -1 || cards[i]->rank > cards[best]->rank)
        {
            best = i;
        }
    }

    if (best == -1) best = 0;   // all stones: first stone is the "highest"
    match_add(out, best);
}

static void copy_prefix(const struct HandMatch *src, struct HandMatch *dst, int n)
{
    match_clear(dst);
    for (int i = 0; i < n && i < src->count; i++)
    {
        match_add(dst, src->cards[i]);
    }
}

int hands_evaluate(struct Card *cards[], int card_count, const struct HandEvalFlags *flags, struct HandEval *out)
{
    struct HandMatch flush, straight;
    struct XSameGroups pairs, triples, quads, quints;

    eval_flush(cards, card_count, flags, &flush);
    eval_straight(cards, card_count, flags, &straight);
    eval_x_same(cards, card_count, 2, &pairs);
    eval_x_same(cards, card_count, 3, &triples);
    eval_x_same(cards, card_count, 4, &quads);
    eval_x_same(cards, card_count, 5, &quints);
    eval_highest(cards, card_count, &out->high_card);

    // Flush Five: five of a kind + flush
    match_clear(&out->flush_five);
    if (quints.count > 0 && match_filled(&flush))
    {
        out->flush_five = quints.groups[0];
    }

    // Flush House: full house + flush (triple cards then pair cards)
    match_clear(&out->flush_house);
    if (triples.count > 0 && pairs.count > 0 && match_filled(&flush))
    {
        for (int i = 0; i < triples.groups[0].count; i++) match_add(&out->flush_house, triples.groups[0].cards[i]);
        for (int i = 0; i < pairs.groups[0].count; i++) match_add(&out->flush_house, pairs.groups[0].cards[i]);
    }

    // Five of a Kind
    match_clear(&out->five_of_a_kind);
    if (quints.count > 0)
    {
        out->five_of_a_kind = quints.groups[0];
    }

    // Straight Flush: flush cards first, then straight cards not in the flush
    match_clear(&out->straight_flush);
    if (match_filled(&flush) && match_filled(&straight))
    {
        for (int i = 0; i < flush.count; i++) match_add(&out->straight_flush, flush.cards[i]);
        for (int i = 0; i < straight.count; i++)
        {
            bool in_flush = false;
            for (int k = 0; k < flush.count; k++)
            {
                if (flush.cards[k] == straight.cards[i]) in_flush = true;
            }
            if (!in_flush) match_add(&out->straight_flush, straight.cards[i]);
        }
    }

    // Four of a Kind
    match_clear(&out->four_of_a_kind);
    if (quads.count > 0)
    {
        out->four_of_a_kind = quads.groups[0];
    }

    // Full House (triple cards then pair cards)
    match_clear(&out->full_house);
    if (triples.count > 0 && pairs.count > 0)
    {
        for (int i = 0; i < triples.groups[0].count; i++) match_add(&out->full_house, triples.groups[0].cards[i]);
        for (int i = 0; i < pairs.groups[0].count; i++) match_add(&out->full_house, pairs.groups[0].cards[i]);
    }

    // Flush / Straight / Three of a Kind / Two Pair / Pair
    out->flush = flush;
    out->straight = straight;

    match_clear(&out->three_of_a_kind);
    if (triples.count > 0)
    {
        out->three_of_a_kind = triples.groups[0];
    }

    match_clear(&out->two_pair);
    if (pairs.count == 2)
    {
        for (int i = 0; i < pairs.groups[0].count; i++) match_add(&out->two_pair, pairs.groups[0].cards[i]);
        for (int i = 0; i < pairs.groups[1].count; i++) match_add(&out->two_pair, pairs.groups[1].cards[i]);
    }

    match_clear(&out->pair);
    if (pairs.count > 0)
    {
        out->pair = pairs.groups[0];
    }

    // Vanilla back-fills from higher hands
    if (match_filled(&out->five_of_a_kind))
    {
        copy_prefix(&out->five_of_a_kind, &out->four_of_a_kind, 4);
    }
    if (match_filled(&out->four_of_a_kind))
    {
        copy_prefix(&out->four_of_a_kind, &out->three_of_a_kind, 3);
    }
    if (match_filled(&out->three_of_a_kind))
    {
        copy_prefix(&out->three_of_a_kind, &out->pair, 2);
    }

    // Best hand (vanilla elseif order)
    if (match_filled(&out->flush_five))        return GAME_POKER_HAND_FLUSH_FIVE;
    if (match_filled(&out->flush_house))       return GAME_POKER_HAND_FLUSH_HOUSE;
    if (match_filled(&out->five_of_a_kind))    return GAME_POKER_HAND_FIVE_OF_A_KIND;
    if (match_filled(&out->straight_flush))    return GAME_POKER_HAND_STRAIGHT_FLUSH;
    if (match_filled(&out->four_of_a_kind))    return GAME_POKER_HAND_FOUR_OF_A_KIND;
    if (match_filled(&out->full_house))        return GAME_POKER_HAND_FULL_HOUSE;
    if (match_filled(&out->flush))             return GAME_POKER_HAND_FLUSH;
    if (match_filled(&out->straight))          return GAME_POKER_HAND_STRAIGHT;
    if (match_filled(&out->three_of_a_kind))   return GAME_POKER_HAND_THREE_OF_A_KIND;
    if (match_filled(&out->two_pair))          return GAME_POKER_HAND_TWO_PAIR;
    if (match_filled(&out->pair))              return GAME_POKER_HAND_PAIR;
    if (match_filled(&out->high_card))          return GAME_POKER_HAND_HIGH_CARD;

    return GAME_POKER_HAND_NONE;
}

static const struct HandMatch *match_for_hand(const struct HandEval *eval, int poker_hand)
{
    switch (poker_hand)
    {
        case GAME_POKER_HAND_FLUSH_FIVE:       return &eval->flush_five;
        case GAME_POKER_HAND_FLUSH_HOUSE:      return &eval->flush_house;
        case GAME_POKER_HAND_FIVE_OF_A_KIND:   return &eval->five_of_a_kind;
        case GAME_POKER_HAND_STRAIGHT_FLUSH:   return &eval->straight_flush;
        case GAME_POKER_HAND_FOUR_OF_A_KIND:   return &eval->four_of_a_kind;
        case GAME_POKER_HAND_FULL_HOUSE:       return &eval->full_house;
        case GAME_POKER_HAND_FLUSH:            return &eval->flush;
        case GAME_POKER_HAND_STRAIGHT:         return &eval->straight;
        case GAME_POKER_HAND_THREE_OF_A_KIND:  return &eval->three_of_a_kind;
        case GAME_POKER_HAND_TWO_PAIR:          return &eval->two_pair;
        case GAME_POKER_HAND_PAIR:              return &eval->pair;
        case GAME_POKER_HAND_HIGH_CARD:        return &eval->high_card;
    }
    return NULL;
}

int hands_get_scoring_cards(const struct HandEval *eval, int best_hand,
                            struct Card *cards[], int card_count,
                            const struct HandEvalFlags *flags, int scoring_cards[])
{
    int scoring_count = 0;

    if (flags->splash)
    {
        for (int i = 0; i < card_count; i++)
        {
            scoring_cards[scoring_count++] = i;
        }
        return scoring_count;
    }

    const struct HandMatch *match = match_for_hand(eval, best_hand);
    if (match != NULL)
    {
        for (int i = 0; i < match->count; i++)
        {
            scoring_cards[scoring_count++] = match->cards[i];
        }
    }

    // "Pure bonus cards": Stones always score, even outside the hand itself
    for (int i = 0; i < card_count; i++)
    {
        if (cards[i]->enhancement != CARD_ENHANCEMENT_STONE) continue;

        bool inside = false;
        for (int k = 0; k < scoring_count; k++)
        {
            if (scoring_cards[k] == i) inside = true;
        }
        if (!inside && scoring_count < HANDS_MAX_CARDS + 1) scoring_cards[scoring_count++] = i;
    }

    return scoring_count;
}

bool hands_contains_flush(const struct HandEval *eval)
{
    return match_filled(&eval->flush);
}

bool hands_contains_straight(const struct HandEval *eval)
{
    return match_filled(&eval->straight);
}

bool hands_contains_pair(const struct HandEval *eval)
{
    return match_filled(&eval->pair);
}

bool hands_contains_three_of_a_kind(const struct HandEval *eval)
{
    return match_filled(&eval->three_of_a_kind);
}

bool hands_contains_four_of_a_kind(const struct HandEval *eval)
{
    return match_filled(&eval->four_of_a_kind);
}

bool hands_contains_two_pair(const struct HandEval *eval)
{
    return match_filled(&eval->two_pair);
}
