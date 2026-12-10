#pragma once

// core/stakes.h — all 8 Balatro Stakes (cumulative, v1.0.0n) and
// Eternal Joker stickers.
// Pure portable C99; no platform headers.

#include "state.h"

#define STAKE_WHITE   0
#define STAKE_RED     1
#define STAKE_GREEN   2
#define STAKE_BLACK   3
#define STAKE_BLUE    4
#define STAKE_PURPLE  5
#define STAKE_ORANGE  6
#define STAKE_GOLD    7

#define STAKE_PERISHABLE_ROUNDS  5
#define STAKE_RENTAL_FEE         3

struct StakeDef
{
    int id;
    const char *name;
    const char *description;
    uint32_t color;
};

extern const struct StakeDef g_stake_defs[STAKE_COUNT];

const struct StakeDef *stake_get_def(int stake);

// Cumulative stake modifiers:
//   White/Red: scaling 1; Green/Black/Blue: scaling 2; Purple/Orange/Gold: scaling 3
int stake_ante_scaling_tier(int stake);

// Red Stake+: Small Blind gives $0 reward money (instead of $3)
int stake_small_blind_reward(int stake);

// Orange Stake+ (balatro_src/game.lua:2004, card.lua:366):
// Booster pack cost increases by (ante - 1) after voucher discount.
bool stake_has_booster_ante_scaling(int stake);
int stake_booster_buy_price(int base_price, int discount_percent, int stake, int ante);

// Apply run-start stake modifiers (ante scaling, Blue Stake -1 discard, Gold Stake -1 hand size).
void stake_apply_to_run(struct GameState *state);

// Sticker compatibility (vanilla v1.0.1o).
bool stake_joker_eternal_compat(int joker_type);
bool stake_joker_perishable_compat(int joker_type);

// Clear sticker flags (for non-shop jokers such as Judgement/Wraith/Soul/Riff-Raff).
void stake_clear_joker_stickers(struct Joker *joker);

// Roll shop/Buffoon pack stickers for the current stake using RNG_STREAM_STAKE.
// Balatro 1.0.0n (game.lua:2001): Black Stake+ rolls 30% Eternal on compatible jokers.
// Perishable and Rental stickers do not exist in 1.0.0n and are never rolled.
void stake_roll_joker_stickers(const struct GameState *state, struct Joker *joker);

// Sticker rule queries.
bool stake_joker_can_sell(const struct Joker *joker);
bool stake_joker_can_destroy(const struct Joker *joker);
bool stake_joker_is_perished(const struct Joker *joker);

// Sticker-aware Joker buy/sell pricing (Rental = $1 buy, $1 + sell_bonus sell).
int stake_joker_buy_price(const struct Joker *joker, int discount_percent);
int stake_joker_sell_price(const struct Joker *joker, int discount_percent);

// End-of-round sticker processing (call once when a round is won):
//   - Rental Jokers deduct $3 each from state->wealth
//   - Perishable Jokers decrement perish_tally; at 0 they become debuffed
// Returns total dollars deducted by Rental Jokers.
int stake_end_of_round_jokers(struct GameState *state);

// Madness Joker select-blind trigger (not on Boss Blinds):
// Gains +X0.5 Mult (param1 += 50) and destroys 1 random other non-Eternal Joker.
// Returns the destroyed joker's original index, or -1 if none destroyed / boss blind.
int stake_madness_on_select_blind(struct GameState *state, int madness_index, bool is_boss);

// Endless mode (vanilla get_blind_amount). Ante 0 and below = 100; antes 1-8
// use the per-stake table; ante 9+ uses a*(1.6+(0.75*c)^d)^c with c = ante-8,
// d = 1+0.2*c, a = the ante-8 value, floored and truncated to 2 significant digits.
// scaling_index is state->ante_score_scaling (0..2).
double stake_ante_base_score(int scaling_index, int ante);

// Ante 8 boss defeated for the first time: show the You Win panel.
// After choosing Endless Mode the run keeps going without another panel.
bool stake_is_win_round(const struct GameState *state);

// You Win panel -> Endless Mode: the run continues past ante 8.
void stake_begin_endless(struct GameState *state);
