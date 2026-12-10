#pragma once

// core/vouchers.h — all 32 vanilla Balatro Vouchers (16 Tier-1 / Tier-2 pairs).
// Pure portable C99; no platform headers.

#include "state.h"

#define VOUCHER_OVERSTOCK           0
#define VOUCHER_OVERSTOCK_PLUS      1
#define VOUCHER_CLEARANCE_SALE      2
#define VOUCHER_LIQUIDATION         3
#define VOUCHER_HONE                4
#define VOUCHER_GLOW_UP             5
#define VOUCHER_REROLL_SURPLUS      6
#define VOUCHER_REROLL_GLUT         7
#define VOUCHER_CRYSTAL_BALL        8
#define VOUCHER_OMEN_GLOBE          9
#define VOUCHER_TELESCOPE           10
#define VOUCHER_OBSERVATORY         11
#define VOUCHER_GRABBER             12
#define VOUCHER_NACHO_TONG          13
#define VOUCHER_WASTEFUL            14
#define VOUCHER_RECYCLOMANCY        15
#define VOUCHER_TAROT_MERCHANT      16
#define VOUCHER_TAROT_TYCOON        17
#define VOUCHER_PLANET_MERCHANT     18
#define VOUCHER_PLANET_TYCOON       19
#define VOUCHER_SEED_MONEY          20
#define VOUCHER_MONEY_TREE          21
#define VOUCHER_BLANK               22
#define VOUCHER_ANTIMATTER          23
#define VOUCHER_MAGIC_TRICK         24
#define VOUCHER_ILLUSION            25
#define VOUCHER_HIEROGLYPH          26
#define VOUCHER_PETROGLYPH          27
#define VOUCHER_DIRECTORS_CUT       28
#define VOUCHER_RETCON              29
#define VOUCHER_PAINT_BRUSH         30
#define VOUCHER_PALETTE             31

#define VOUCHER_BASE_COST           10
#define VOUCHER_BOSS_REROLL_COST    10

#define HINT_VOUCHER_LENGTH         4

struct VoucherDef
{
    int type;
    const char *name;
    int tier;       // 1 or 2
    int prereq;     // -1 for tier 1, tier-1 voucher type for tier 2
    int cost;       // $10 base
    int u, v;       // sprite coordinates in Vouchers.png
    const char *hint_lines[HINT_VOUCHER_LENGTH];
};

extern const struct VoucherDef g_voucher_defs[VOUCHER_TYPE_COUNT];

// Initialize voucher state at the start of a new run and roll Ante 1's voucher.
void voucher_init_run(struct GameState *state);

// Query ownership.
bool voucher_is_owned(const struct GameState *state, int type);

// True if `type` is eligible to appear in the pool (not owned; if Tier 2, Tier 1 owned).
bool voucher_can_appear(const struct GameState *state, int type);

// Roll a random eligible voucher from RNG_STREAM_VOUCHER, skipping `excluded`.
// Returns -1 if no eligible vouchers remain.
int voucher_pick_next(const struct GameState *state, const int *excluded, int excluded_count);

// Populate `state->shop.vouchers[]` when entering a shop.
// Preserves `state->current_ante_voucher` across shops in the same ante until bought.
void voucher_shop_enter(struct GameState *state);

// Add one extra voucher to the current shop (e.g. from Voucher Tag).
// Returns the added slot index, or -1 if full or no eligible vouchers remain.
int voucher_add_extra_to_shop(struct GameState *state);

// Advance to a new ante: reset boss_rerolled_this_ante and roll a new ante voucher.
void voucher_on_new_ante(struct GameState *state);

// Current buy price of any voucher (base $10 with Clearance Sale / Liquidation discount).
int voucher_buy_price(const struct GameState *state);

// Redeem a voucher: mark owned and apply all immediate effects.
// Does NOT deduct wealth (caller checks funds and charges price, or calls for free deck starts).
// Returns false if invalid or already owned.
bool voucher_redeem(struct GameState *state, int type);

// Buy and redeem the voucher in shop slot `slot_index` (checks funds and deducts wealth).
bool voucher_buy_from_shop(struct GameState *state, int slot_index, bool has_credit_card);

// --- Passive effect accessors ---

// Clearance Sale (25%) / Liquidation (50%).
int voucher_discount_percent(const struct GameState *state);

// Hone (2x) / Glow Up (4x) edition rate multiplier (default 1).
int voucher_edition_rate(const struct GameState *state);

// Poll a joker edition using vanilla poll_edition probabilities scaled by Hone / Glow Up.
int voucher_poll_joker_edition(const struct GameState *state);

// Seed Money ($50) / Money Tree ($100) interest cap (default $25 -> max $5 interest).
int voucher_interest_cap(const struct GameState *state);

// Shop appearance weights (Tarot Merchant 9.6 / Tycoon 32; Planet Merchant 9.6 / Tycoon 32;
// Magic Trick / Illusion playing card weight 4.0).
double voucher_tarot_rate(const struct GameState *state);
double voucher_planet_rate(const struct GameState *state);
double voucher_playing_card_rate(const struct GameState *state);

// Roll the item type for a shop single slot using weighted rates.
// `spectral_rate` is 0.0 normally and 2.0 for Ghost Deck.
enum ItemType voucher_roll_shop_item_type(const struct GameState *state, double spectral_rate);

// Playing card buy price in shop ($1 + edition surcharge, discounted).
int voucher_shop_card_buy_price(const struct GameState *state, const struct Card *card);

// Apply Illusion voucher modifiers to a newly created shop playing card.
void voucher_illusion_roll_card(const struct GameState *state, struct Card *card);

// Omen Globe: 20% chance for a card in an Arcana Pack to be a Spectral card.
bool voucher_omen_globe_roll(const struct GameState *state);

// Telescope: returns the Planet type matching the player's most-played visible poker hand
// (tie-breaking from highest hand rank down, matching vanilla), or -1 if Telescope not owned
// or no poker hand has been played yet.
int voucher_telescope_planet(const struct GameState *state);

// Observatory: returns true if the held consumable at `consumable_idx` triggers Observatory
// (Observatory owned, consumable is a Planet matching `poker_hand`). Gives X1.5 Mult (150).
bool voucher_observatory_matches(const struct GameState *state, int consumable_idx, int poker_hand);

// Director's Cut (1x/ante) / Retcon (unlimited): can reroll current ante's Boss Blind for $10.
bool voucher_can_reroll_boss(const struct GameState *state, bool has_credit_card);

// Reroll the current ante's Boss Blind (charges $10, marks boss_rerolled_this_ante,
// picks a different eligible boss blind). Returns true on success.
bool voucher_reroll_boss(struct GameState *state, const struct BlindType blind_types[GAME_BLIND_TYPE_COUNT], bool has_credit_card);
