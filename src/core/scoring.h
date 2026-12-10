#pragma once

// core/scoring.h — unified per-card retrigger model (vanilla rules).
//
// Single source of truth for how many times a card triggers (plan 3.1):
//   repeats = 1 + red_seal
//           + Hack (played 2/3/4/5)
//           + Dusk (final hand of round)
//           + Sock and Buskin (played face cards)
//           + Hanging Chad (first scoring card, retriggers 2x each)
//           + Seltzer (while hands remain)
//           + Mime (held in hand abilities)
// Every contribution counts Blueprint/Brainstorm copies, which the caller
// does by counting resolved joker types.

#include "state.h"

struct RetriggerSources
{
    int hack;               // resolved count of Hack
    int dusk;               // resolved count of Dusk
    int sock_and_buskin;    // resolved count of Sock and Buskin
    int hanging_chad;       // resolved count of Hanging Chad
    int seltzer_active;     // 1 while a Seltzer still has hands left
    int mime;               // resolved count of Mime
};

// Total trigger count for a PLAYED scoring card (>= 1).
// `is_first_scoring_card` / `is_final_hand` / `is_face` are resolved by the
// caller (face includes the Pareidolia case).
int scoring_played_card_repeats(const struct Card *card,
                                bool is_first_scoring_card,
                                bool is_final_hand,
                                bool is_face,
                                const struct RetriggerSources *sources);

// Total trigger count for a card HELD IN HAND (steel effects, held joker
// abilities); the caller gates on the card actually having a held effect.
int scoring_held_card_repeats(const struct Card *card,
                              const struct RetriggerSources *sources);
