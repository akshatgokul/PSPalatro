#include "scoring.h"

// core/scoring.c

static bool is_hack_rank(const struct Card *card)
{
    if (card->enhancement == CARD_ENHANCEMENT_STONE) return false;

    // CARD_RANK_2 == 0, so the lower bound is implicit
    return card->rank <= CARD_RANK_5;
}

int scoring_played_card_repeats(const struct Card *card,
                                bool is_first_scoring_card,
                                bool is_final_hand,
                                bool is_face,
                                const struct RetriggerSources *sources)
{
    int extra = 0;

    // Red seal: retrigger this card's own scoring effect once more
    if (card->seal == CARD_SEAL_RED) extra++;

    if (sources->hack > 0 && is_hack_rank(card)) extra += sources->hack;
    if (sources->dusk > 0 && is_final_hand) extra += sources->dusk;
    if (sources->sock_and_buskin > 0 && is_face) extra += sources->sock_and_buskin;
    // Hanging Chad retriggers the first scoring card 2 times (per copy)
    if (sources->hanging_chad > 0 && is_first_scoring_card) extra += 2 * sources->hanging_chad;
    if (sources->seltzer_active > 0) extra += sources->seltzer_active;

    return 1 + extra;
}

int scoring_held_card_repeats(const struct Card *card,
                              const struct RetriggerSources *sources)
{
    int extra = 0;

    // Red seal retriggers held-in-hand abilities
    if (card->seal == CARD_SEAL_RED) extra++;

    // Mime: "Retrigger all card held in hand abilities"
    if (sources->mime > 0) extra += sources->mime;

    return 1 + extra;
}
