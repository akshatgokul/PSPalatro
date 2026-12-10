#pragma once

// core/decks.h — all 15 vanilla Balatro Decks (Back).
// Pure portable C99; no platform headers.

#include "state.h"
#include "challenges.h"

#define DECK_RED        0
#define DECK_BLUE       1
#define DECK_YELLOW     2
#define DECK_GREEN      3
#define DECK_BLACK      4
#define DECK_MAGIC      5
#define DECK_NEBULA     6
#define DECK_GHOST      7
#define DECK_ABANDONED  8
#define DECK_CHECKERED  9
#define DECK_ZODIAC     10
#define DECK_PAINTED    11
#define DECK_ANAGLYPH   12
#define DECK_PLASMA     13
#define DECK_ERRATIC    14

#define HINT_DECK_LENGTH 4

struct DeckDef
{
    int type;
    const char *name;
    int u, v;
    const char *hint_lines[HINT_DECK_LENGTH];
};

extern const struct DeckDef g_deck_defs[DECK_TYPE_COUNT];

// Build `state->all_cards` and `state->full_deck` for `state->selected_deck`:
// - Abandoned: 40 cards (no J, Q, K)
// - Checkered: 26 Spades + 26 Hearts (Clubs -> Spades, Diamonds -> Hearts)
// - Erratic: 52 cards with randomized rank & suit from RNG_STREAM_DECK
// - All other decks: standard 52-card deck (4 suits x 13 ranks)
void deck_build_full_deck(struct GameState *state);

// Cards in the starting deck (Erosion counts against it): 40 for Abandoned, else 52.
int deck_starting_size(int deck_type);

// Apply deck starting bonuses (hands, discards, wealth, joker/consumable slots,
// hand size, starting vouchers, starting consumables) to `state`.
// Call after base run stats and voucher_init_run() have been initialized.
void deck_apply_to_run(struct GameState *state);

// Plasma Deck: balances Chips and Mult right before multiplying score:
//   tot = chips + mult; balanced = floor(tot / 2); chips = balanced; mult = balanced.
// No-op for all other decks. Returns true if balanced.
bool deck_plasma_balance(const struct GameState *state, double *chips, double *mult);

// Plasma Deck scales base Blind score by 2.0x; all other decks return 1.0.
double deck_ante_scaling(const struct GameState *state);

// Anaglyph Deck: after defeating each Boss Blind, gain a Double Tag.
// No-op for other decks. Returns true if a Double Tag was added.
bool deck_on_boss_defeat(struct GameState *state);

// Green Deck disables interest; all other decks earn interest.
bool deck_has_interest(const struct GameState *state);

// Money per remaining hand at cashout ($2 for Green Deck, $1 otherwise).
int deck_money_per_hand(const struct GameState *state);

// Money per remaining discard at cashout ($1 for Green Deck, $0 otherwise).
int deck_money_per_discard(const struct GameState *state);

// Spectral card weight in shop singles (2.0 for Ghost Deck, 0.0 otherwise).
double deck_spectral_rate(const struct GameState *state);

// Active challenge (NULL = normal run). Set by challenge_activate(); state->challenge is the persisted copy.
// Core pickers (tags, bosses, vouchers, spectrals) read it so their signatures stay unchanged.
const struct ChallengeDef *challenge_active(void);
void challenge_activate(int challenge);     // -1 = none; out-of-range = none
