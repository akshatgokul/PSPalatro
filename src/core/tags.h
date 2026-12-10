#pragma once

// core/tags.h — Blind skipping and all 24 vanilla Balatro Tags.
// Pure portable C99; no platform headers.

#include "state.h"

#define TAG_UNCOMMON     0
#define TAG_RARE         1
#define TAG_NEGATIVE     2
#define TAG_FOIL         3
#define TAG_HOLOGRAPHIC  4
#define TAG_POLYCHROME   5
#define TAG_INVESTMENT   6
#define TAG_VOUCHER      7
#define TAG_BOSS         8
#define TAG_STANDARD     9
#define TAG_CHARM        10
#define TAG_METEOR       11
#define TAG_BUFFOON      12
#define TAG_HANDY        13
#define TAG_GARBAGE      14
#define TAG_ETHEREAL     15
#define TAG_COUPON       16
#define TAG_DOUBLE       17
#define TAG_JUGGLE       18
#define TAG_D6           19
#define TAG_TOP_UP       20
#define TAG_SKIP         21   // Speed Tag
#define TAG_ORBITAL      22
#define TAG_ECONOMY      23

#define TAG_INVESTMENT_REWARD   25   // 1.0.1f Investment Tag ($25 after Boss Blind)
#define TAG_ECONOMY_MAX_GAIN    40   // max +$40 when doubling wealth
#define TAG_JUGGLE_HAND_BONUS   3    // +3 hand size for next round
#define TAG_SKIP_MONEY_PER_SKIP 5    // $5 per blind skipped this run
#define TAG_ORBITAL_LEVELS      3    // +3 levels to pre-rolled poker hand

#define HINT_TAG_LENGTH         3

struct TagDef
{
    int type;
    const char *name;
    int min_ante;
    int u, v;
    const char *hint_lines[HINT_TAG_LENGTH];
};

extern const struct TagDef g_tag_defs[TAG_TYPE_COUNT];

// Summary of side effects returned when immediate/new_blind_choice tags resolve.
struct TagActionResult
{
    int money_gained;
    int top_up_jokers_to_create;
    int packs_queued;
    int boss_rerolls;
    int orbital_upgrades;
};

// Initialize tag/skip state at run start and roll Ante 1 Small/Big blind tags.
void tag_init_run(struct GameState *state);

// True if `type` can appear at the given ante (respects min_ante).
bool tag_can_appear(int type, int ante);

// Pick a random eligible tag for `ante` from RNG_STREAM_TAG.
int tag_pick_next(int ante);

// Roll Small Blind (index 0) and Big Blind (index 1) tags for the current ante
// (including pre-rolling orbital_hand for Orbital Tag).
void tag_roll_ante_blind_tags(struct GameState *state);

// Add a tag to `state->active_tags[]`.
// If `type != TAG_DOUBLE`, consumes all queued Double Tags and appends a copy
// of `{type, orbital_hand}` for each Double Tag consumed. Keeps `state->double_tags` synced.
void tag_add(struct GameState *state, int type, int orbital_hand);

// Resolve all queued `immediate` and `new_blind_choice` tags (Handy, Garbage, Speed,
// Economy, Orbital, Top-Up, Boss, Charm, Standard, Meteor, Buffoon, Ethereal).
void tag_resolve_immediate(struct GameState *state,
                           const struct BlindType blind_types[GAME_BLIND_TYPE_COUNT],
                           struct TagActionResult *out_result);

// True if the current blind can be skipped (stage == BLINDS and blind is Small or Big).
bool tag_can_skip_blind(const struct GameState *state);

// Skip the current Small/Big Blind: increments skips, adds its tag (with Double Tag chain),
// advances blind (Small -> Big -> Boss), and resolves immediate/new_blind_choice tags.
bool tag_skip_blind(struct GameState *state,
                    const struct BlindType blind_types[GAME_BLIND_TYPE_COUNT],
                    struct TagActionResult *out_result);

// Throwback Joker X-Mult (stored x100): 100 + 25 * skips (never resets).
int tag_throwback_mult_x100(int skips);

// Round start (`round_start_bonus`): consumes all Juggle Tags, adding +3 temp hand size each.
void tag_on_round_start(struct GameState *state);

// Round end: clears temporary hand size bonus from Juggle Tag.
void tag_on_round_end(struct GameState *state);

// Boss Blind cashout (`eval`): consumes all Investment Tags if `is_boss`, returns total $ payout.
int tag_on_boss_defeat_cashout(struct GameState *state, bool is_boss);

// Shop entry (`shop_start` + `voucher_add`):
// - Consumes up to 1 D6 Tag -> sets `state->shop_d6_active = true`
// - Consumes all Voucher Tags -> adds extra vouchers to `state->shop.vouchers[]`
void tag_on_shop_start(struct GameState *state);

// Shop joker creation (`store_joker_create`):
// If an Uncommon or Rare Tag is queued (FIFO), consumes it and returns
// JOKER_RARITY_UNCOMMON or JOKER_RARITY_RARE (caller makes that shop item free).
// Returns -1 if none queued.
int tag_consume_store_joker_create(struct GameState *state);

// Shop joker modification (`store_joker_modify`):
// If `joker->edition == CARD_EDITION_BASE` and an edition tag (Foil/Holo/Poly/Negative)
// is queued (FIFO), consumes it, sets `joker->edition`, sets `*free_override = true`, returns true.
bool tag_consume_store_joker_modify(struct GameState *state, struct Joker *joker, bool *free_override);

// Shop final pass (`shop_final_pass`):
// Consumes up to 1 Coupon Tag and marks all initial shop items & boosters `free_override = true`.
bool tag_on_shop_final_pass(struct GameState *state);

// Pop the next queued free booster pack from `pending_tag_packs[]` (FIFO).
// Returns false if queue is empty.
bool tag_pop_pending_pack(struct GameState *state, int *out_type, int *out_size);
