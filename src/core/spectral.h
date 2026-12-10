#pragma once

// core/spectral.h — the 18 Spectral cards (vanilla card.lua use_consumeable /
// can_use_consumeable). Pure state mutation on a GameState so it can be
// host-tested; the game layer only animates and creates the rolled joker.

#include "state.h"

#define SPECTRAL_MAX_DESTROYED  5   // Immolate
#define SPECTRAL_MAX_CREATED    4   // Incantation

struct SpectralResult
{
    // cards removed from hand + full deck (Familiar/Grim/Incantation/Immolate)
    struct Card *destroyed[SPECTRAL_MAX_DESTROYED];
    int destroyed_count;

    // cards added to hand + full deck (Familiar/Grim/Incantation/Cryptid)
    struct Card *created[SPECTRAL_MAX_CREATED];
    int created_count;

    int create_joker_rarity;    // -1 none; RARE (Wraith) or LEGENDARY (The Soul)
    bool level_up_all_hands;    // Black Hole
};

// `hand_active`: a hand is on screen (round in progress or a pack opened
// with a hand), the vanilla SELECTING_HAND / *_PACK state gate.
bool spectral_can_use(const struct GameState *gs, int type, bool hand_active);

// Apply the effect. Requires spectral_can_use() to be true.
void spectral_use(struct GameState *gs, int type, struct SpectralResult *res);

// poll_edition(key, nil, no_neg=true, guaranteed=true): Foil 50% / Holo 35% / Poly 15%
int spectral_poll_guaranteed_edition(int stream);

// The 0.3% "soulable" roll for pack cards (create_card): returns
// SPECTRAL_TYPE_SOUL / SPECTRAL_TYPE_BLACK_HOLE or -1. Black Hole is rolled
// second and overrides, like vanilla.
int spectral_roll_hidden(bool soul_allowed, bool black_hole_allowed);

// One card of a Spectral pack: hidden roll first, otherwise a regular
// spectral not already in `excluded`.
int spectral_pick_pack_type(const int excluded[], int excluded_count);

// A regular (non-hidden) spectral not in `excluded` (Seance, Sixth Sense).
int spectral_pick_type(const int excluded[], int excluded_count);
