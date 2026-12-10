#include "stakes.h"
#include "shop.h"
#include "decks.h"
#include "rng.h"

#include <math.h>
#include <float.h>

// core/stakes.c — all 8 Balatro Stakes (cumulative, v1.0.1f) and
// Eternal Joker stickers.

const struct StakeDef g_stake_defs[STAKE_COUNT] = {
    { STAKE_WHITE,  "White Stake",  "Base Difficulty",                                    0xFFFFFFFFu },
    { STAKE_RED,    "Red Stake",    "Small Blind gives no reward money",                  0xFF555FFEu },
    { STAKE_GREEN,  "Green Stake",  "Required score scales faster for each Ante",         0xFF86BD35u },
    { STAKE_BLACK,  "Black Stake",  "Shop can have Eternal Jokers",                       0xFF3C3A2Eu },
    { STAKE_BLUE,   "Blue Stake",   "-1 Discard",                                         0xFFFF9D00u },
    { STAKE_PURPLE, "Purple Stake", "Required score scales faster for each Ante",         0xFF9C557Bu },
    { STAKE_ORANGE, "Orange Stake", "Shop can have Perishable Jokers",                    0xFF0098FFu },
    { STAKE_GOLD,   "Gold Stake",   "Shop can have Rental Jokers",                        0xFF49B3EFu },
};

const struct StakeDef *stake_get_def(int stake)
{
    if (stake < 0 || stake >= STAKE_COUNT) return &g_stake_defs[STAKE_WHITE];
    return &g_stake_defs[stake];
}

int stake_ante_scaling_tier(int stake)
{
    if (stake >= STAKE_PURPLE) return 3;
    if (stake >= STAKE_GREEN)  return 2;
    return 1;
}

int stake_small_blind_reward(int stake)
{
    return (stake >= STAKE_RED) ? 0 : 3;
}

bool stake_has_booster_ante_scaling(int stake)
{
    // 1.0.1f scrapped Orange booster-price scaling. Kept so callers compile; always false.
    (void)stake;
    return false;
}

int stake_booster_buy_price(int base_price, int discount_percent, int stake, int ante)
{
    // balatro_src/card.lua:365-366: discount first, then + (ante - 1) on Orange Stake+
    int cost = shop_apply_discount(base_price, discount_percent);
    if (stake_has_booster_ante_scaling(stake))
    {
        cost += ante - 1;
    }
    return cost;
}

void stake_apply_to_run(struct GameState *state)
{
    if (state->selected_stake < 0 || state->selected_stake >= STAKE_COUNT)
    {
        state->selected_stake = STAKE_WHITE;
    }

    // settings.ini ante_score_scaling stays a floor so the stake can only raise it
    state->ante_score_scaling = MAX(state->ante_score_scaling, stake_ante_scaling_tier(state->selected_stake) - 1);

    if (state->selected_stake >= STAKE_BLUE)
    {
        // balatro_src/game.lua:2002
        state->total_discards = MAX(0, state->total_discards - 1);
    }

    // 1.0.1f: Gold Stake no longer reduces hand size. Rental stickers replace it.
}

bool stake_joker_eternal_compat(int joker_type)
{
    // Vanilla v1.0.1o: 11 self-destructing or sell-to-trigger Jokers cannot be Eternal
    switch (joker_type)
    {
        case JOKER_TYPE_GROS_MICHEL:
        case JOKER_TYPE_ICE_CREAM:
        case JOKER_TYPE_CAVENDISH:
        case JOKER_TYPE_TURTLE_BEAN:
        case JOKER_TYPE_DIET_COLA:
        case JOKER_TYPE_POPCORN:
        case JOKER_TYPE_RAMEN:
        case JOKER_TYPE_SELTZER:
        case JOKER_TYPE_MR_BONES:
        case JOKER_TYPE_LUCHADOR:
        case JOKER_TYPE_INVISIBLE_JOKER:
            return false;
        default:
            return true;
    }
}

bool stake_joker_perishable_compat(int joker_type)
{
    // Vanilla v1.0.1o: scaling Jokers cannot spawn with Perishable
    switch (joker_type)
    {
        case JOKER_TYPE_CEREMONIAL_DAGGER:
        case JOKER_TYPE_RIDE_THE_BUS:
        case JOKER_TYPE_RUNNER:
        case JOKER_TYPE_CONSTELLATION:
        case JOKER_TYPE_GREEN_JOKER:
        case JOKER_TYPE_RED_CARD:
        case JOKER_TYPE_MADNESS:
        case JOKER_TYPE_SQUARE_JOKER:
        case JOKER_TYPE_VAMPIRE:
        case JOKER_TYPE_HOLOGRAM:
        case JOKER_TYPE_ROCKET:
        case JOKER_TYPE_OBELISK:
        case JOKER_TYPE_LUCKY_CAT:
        case JOKER_TYPE_FLASH_CARD:
        case JOKER_TYPE_SPARE_TROUSERS:
        case JOKER_TYPE_CASTLE:
        case JOKER_TYPE_CAMPFIRE:
        case JOKER_TYPE_THROWBACK:
        case JOKER_TYPE_GLASS_JOKER:
        case JOKER_TYPE_WEE_JOKER:
        case JOKER_TYPE_HIT_THE_ROAD:
        case JOKER_TYPE_CANIO:
        case JOKER_TYPE_YORICK:
            return false;
        default:
            return true;
    }
}

void stake_clear_joker_stickers(struct Joker *joker)
{
    joker->eternal = challenge_all_eternal(challenge_active());   // every freshly created joker
    joker->perishable = false;
    joker->perish_tally = 0;
    joker->rental = false;
}

void stake_roll_joker_stickers(const struct GameState *state, struct Joker *joker)
{
    stake_clear_joker_stickers(joker);

    if (state->selected_stake >= STAKE_BLACK)
    {
        // 1.0.1f: one poll. >0.7 Eternal (Black+). (0.4, 0.7] Perishable (Orange+),
        // mutually exclusive with Eternal. Rental (Gold+) is a separate 30% roll.
        double ep = rng_double(RNG_STREAM_STAKE, 0.0, 1.0);
        if (ep > 0.7 && stake_joker_eternal_compat(joker->type))
        {
            joker->eternal = true;
        }
        else if (state->selected_stake >= STAKE_ORANGE && ep > 0.4 && ep <= 0.7 &&
                 stake_joker_perishable_compat(joker->type))
        {
            joker->perishable = true;
            joker->perish_tally = 5;
        }
        if (state->selected_stake >= STAKE_GOLD)
        {
            double rp = rng_double(RNG_STREAM_STAKE, 0.0, 1.0);
            if (rp > 0.7) joker->rental = true;
        }
    }
}

bool stake_joker_can_sell(const struct Joker *joker)
{
    return !joker->eternal;
}

bool stake_joker_can_destroy(const struct Joker *joker)
{
    return !joker->eternal;
}

bool stake_joker_is_perished(const struct Joker *joker)
{
    return joker->perishable && joker->perish_tally <= 0;
}

int stake_joker_buy_price(const struct Joker *joker, int discount_percent)
{
    if (joker->rental) return 1;
    return shop_joker_buy_price(joker->value, joker->edition, discount_percent);
}

int stake_joker_sell_price(const struct Joker *joker, int discount_percent)
{
    if (joker->rental) return 1 + joker->sell_bonus;
    return shop_joker_sell_price(shop_joker_buy_price(joker->value, joker->edition, discount_percent),
                                 joker->sell_bonus);
}

int stake_end_of_round_jokers(struct GameState *state)
{
    int rental_total = 0;

    for (int i = 0; i < state->jokers.joker_count; i++)
    {
        struct Joker *j = &state->jokers.jokers[i];
        if (j->rental)
        {
            state->wealth -= STAKE_RENTAL_FEE;
            rental_total += STAKE_RENTAL_FEE;
        }
        if (j->perishable)
        {
            if (j->perish_tally > 0)
            {
                j->perish_tally--;
            }
            if (j->perish_tally <= 0)
            {
                j->debuffed = true;
            }
        }
    }

    return rental_total;
}

int stake_madness_on_select_blind(struct GameState *state, int madness_index, bool is_boss)
{
    if (is_boss) return -1;
    if (madness_index < 0 || madness_index >= state->jokers.joker_count) return -1;

    struct Joker *madness = &state->jokers.jokers[madness_index];
    if (madness->debuffed) return -1;

    // Madness always scales +X0.5 Mult (x100 = +50) on Small/Big Blind, even if no victim exists
    madness->param1 += 50;

    int candidates[MAX_JOKERS];
    int count = 0;
    for (int i = 0; i < state->jokers.joker_count; i++)
    {
        if (i == madness_index) continue;
        if (stake_joker_can_destroy(&state->jokers.jokers[i]))
        {
            candidates[count++] = i;
        }
    }

    if (count == 0) return -1;

    int victim = candidates[rng_range(RNG_STREAM_EVENT, 0, count - 1)];
    if (state->jokers.jokers[victim].edition == CARD_EDITION_NEGATIVE && state->jokers.negative_count > 0)
    {
        state->jokers.negative_count--;
    }
    for (int j = victim + 1; j < state->jokers.joker_count; j++)
    {
        state->jokers.jokers[j - 1] = state->jokers.jokers[j];
    }
    state->jokers.joker_count--;
    return victim;
}

// ---------- endless curve ----------

#define STAKE_WIN_ANTE 8

static const double g_stake_ante_amounts[3][STAKE_WIN_ANTE + 1] = {
    // vanilla get_blind_amount (balatro_src misc_functions.lua:824), scaling 1..3; index 0 is ante 0
    // 1.0.1f ante bases (wiki Update 1.0.1f). Index 0 is ante 0.
    {100, 300,  800, 2000,  5000, 11000, 20000,  35000,  50000},
    {100, 300,  900, 2600,  8000, 20000, 36000,  60000, 100000},
    {100, 300, 1000, 3200,  9000, 25000, 60000, 110000, 200000},
};

double stake_ante_base_score(int scaling_index, int ante)
{
    if (scaling_index < 0) scaling_index = 0;
    if (scaling_index > 2) scaling_index = 2;
    if (ante < 1) return 100.0;
    if (ante <= STAKE_WIN_ANTE) return g_stake_ante_amounts[scaling_index][ante];

    double a = g_stake_ante_amounts[scaling_index][STAKE_WIN_ANTE];
    double c = ante - STAKE_WIN_ANTE;
    double d = 1.0 + 0.2 * c;
    double amount = floor(a * pow(1.6 + pow(0.75 * c, d), c));
    if (!(amount <= DBL_MAX)) return DBL_MAX;   // (x87 keeps >1e308 finite in a register, so compare, don't isfinite) beyond ~1e308 (ante 39 on the harshest scaling): vanilla's fmod would give NaN and the blind could never be beaten
    return amount - fmod(amount, pow(10.0, floor(log10(amount) - 1.0)));
}

bool stake_is_win_round(const struct GameState *state)
{
    return !state->endless && state->ante == STAKE_WIN_ANTE && state->blind > GAME_BLIND_LARGE;
}

void stake_begin_endless(struct GameState *state)
{
    state->endless = true;
}
