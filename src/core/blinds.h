#pragma once

// core/blinds.h — Boss Blind framework & all 28 boss effects (vanilla blind.lua).
// Pure C, shared between PSP runtime and host unit tests.

#include "state.h"

int blind_current_type(const struct GameState *state);
bool blind_current_is_boss(const struct GameState *state);

// Non-repeating boss selection per ante cycle (showdown bosses every 8th ante).
int blind_pick_boss(bool boss_used[GAME_BLIND_TYPE_COUNT],
                    int ante,
                    const struct BlindType types[GAME_BLIND_TYPE_COUNT]);

// Card debuffing (The Club, The Goad, The Window, The Head, The Plant,
// The Pillar, Verdant Leaf).
void blind_debuff_card(const struct GameState *state,
                       struct Card *card,
                       bool smeared,
                       bool pareidolia);
void blind_refresh_all_debuffs(struct GameState *state,
                               bool smeared,
                               bool pareidolia);

// Lifecycle hooks (blind.lua: set_blind, disable, defeat, new ante).
void blind_on_start(struct GameState *state, bool smeared, bool pareidolia);
bool blind_disable(struct GameState *state, bool smeared, bool pareidolia);
void blind_on_defeat(struct GameState *state);
void blind_on_new_ante(struct GameState *state);

// Draw hooks (The House, The Mark, The Fish, The Wheel; Cerulean Bell,
// Crimson Heart; The Serpent draw count).
bool blind_stay_flipped(const struct GameState *state,
                        const struct Card *card,
                        bool pareidolia,
                        int oops_count);
void blind_on_drawn_to_hand(struct GameState *state);
int blind_draw_count(const struct GameState *state, int hand_size);

// Play hooks (The Hook, Crimson Heart, The Fish, The Tooth; The Psychic,
// The Eye, The Mouth, The Arm, The Ox; The Flint).
int blind_on_press_play(struct GameState *state, struct Card *hook_discarded_out[2]);
bool blind_debuff_hand(struct GameState *state,
                       int poker_hand,
                       int played_card_count,
                       const struct PlanetType planets[PLANET_TYPE_COUNT],
                       bool check_only);
bool blind_modify_hand(struct GameState *state, double *base_chips, double *base_mult);

// Target chip score accounting for The Wall / Violet Vessel disable scaling.
double blind_effective_score(const struct GameState *state, double ante_base_score);
