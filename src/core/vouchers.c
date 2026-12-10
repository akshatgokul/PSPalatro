#include "vouchers.h"

// core/vouchers.c — all 32 vanilla Balatro Vouchers.

#include "rng.h"
#include "decks.h"
#include "shop.h"
#include "blinds.h"

const struct VoucherDef g_voucher_defs[VOUCHER_TYPE_COUNT] = {
    { VOUCHER_OVERSTOCK,       "Overstock",       1, -1,                      10, 0, 0, { "#5+1#- card slot", "available in shop", NULL, NULL } },
    { VOUCHER_OVERSTOCK_PLUS,  "Overstock Plus",  2, VOUCHER_OVERSTOCK,       10, 0, 1, { "#5+1#- card slot", "available in shop", NULL, NULL } },
    { VOUCHER_CLEARANCE_SALE,  "Clearance Sale",  1, -1,                      10, 3, 0, { "All cards and packs", "in shop are #525%#- off", NULL, NULL } },
    { VOUCHER_LIQUIDATION,     "Liquidation",     2, VOUCHER_CLEARANCE_SALE,  10, 3, 1, { "All cards and packs", "in shop are #550%#- off", NULL, NULL } },
    { VOUCHER_HONE,            "Hone",            1, -1,                      10, 4, 0, { "#dFoil#-, #dHolographic#-,", "and #dPolychrome#- cards", "appear #52X#- more often", NULL } },
    { VOUCHER_GLOW_UP,         "Glow Up",         2, VOUCHER_HONE,            10, 4, 1, { "#dFoil#-, #dHolographic#-,", "and #dPolychrome#- cards", "appear #54X#- more often", NULL } },
    { VOUCHER_REROLL_SURPLUS,  "Reroll Surplus",  1, -1,                      10, 0, 2, { "Rerolls cost", "#4$2#- less", NULL, NULL } },
    { VOUCHER_REROLL_GLUT,     "Reroll Glut",     2, VOUCHER_REROLL_SURPLUS,  10, 0, 3, { "Rerolls cost", "#4$2#- less", NULL, NULL } },
    { VOUCHER_CRYSTAL_BALL,    "Crystal Ball",    1, -1,                      10, 2, 2, { "#5+1#- consumable slot", NULL, NULL, NULL } },
    { VOUCHER_OMEN_GLOBE,      "Omen Globe",      2, VOUCHER_CRYSTAL_BALL,    10, 2, 3, { "#3Spectral#- cards may", "appear in any of", "the #5Arcana Packs#-", NULL } },
    { VOUCHER_TELESCOPE,       "Telescope",       1, -1,                      10, 3, 2, { "#5Celestial Packs#- always", "contain the #3Planet#-", "card for your most", "played #5poker hand#-" } },
    { VOUCHER_OBSERVATORY,     "Observatory",     2, VOUCHER_TELESCOPE,       10, 3, 3, { "#3Planet#- cards in your", "#5consumable#- area give", "#1#cX1.5#- Mult for their", "specified #5poker hand#-" } },
    { VOUCHER_GRABBER,         "Grabber",         1, -1,                      10, 5, 0, { "Permanently gain", "#3+1#- hand per round", NULL, NULL } },
    { VOUCHER_NACHO_TONG,      "Nacho Tong",      2, VOUCHER_GRABBER,         10, 5, 1, { "Permanently gain", "#3+1#- hand per round", NULL, NULL } },
    { VOUCHER_WASTEFUL,        "Wasteful",        1, -1,                      10, 6, 0, { "Permanently gain", "#2+1#- discard each round", NULL, NULL } },
    { VOUCHER_RECYCLOMANCY,    "Recyclomancy",    2, VOUCHER_WASTEFUL,        10, 6, 1, { "Permanently gain", "#2+1#- discard each round", NULL, NULL } },
    { VOUCHER_TAROT_MERCHANT,  "Tarot Merchant",  1, -1,                      10, 1, 0, { "#dTarot#- cards appear", "#52X#- more frequently", "in the shop", NULL } },
    { VOUCHER_TAROT_TYCOON,    "Tarot Tycoon",    2, VOUCHER_TAROT_MERCHANT,  10, 1, 1, { "#dTarot#- cards appear", "#54X#- more frequently", "in the shop", NULL } },
    { VOUCHER_PLANET_MERCHANT, "Planet Merchant", 1, -1,                      10, 2, 0, { "#3Planet#- cards appear", "#52X#- more frequently", "in the shop", NULL } },
    { VOUCHER_PLANET_TYCOON,   "Planet Tycoon",   2, VOUCHER_PLANET_MERCHANT, 10, 2, 1, { "#3Planet#- cards appear", "#54X#- more frequently", "in the shop", NULL } },
    { VOUCHER_SEED_MONEY,      "Seed Money",      1, -1,                      10, 1, 2, { "Raise the cap on", "interest earned in", "each round to #4$10#-", NULL } },
    { VOUCHER_MONEY_TREE,      "Money Tree",      2, VOUCHER_SEED_MONEY,      10, 1, 3, { "Raise the cap on", "interest earned in", "each round to #4$20#-", NULL } },
    { VOUCHER_BLANK,           "Blank",           1, -1,                      10, 7, 0, { "Does nothing?", NULL, NULL, NULL } },
    { VOUCHER_ANTIMATTER,      "Antimatter",      2, VOUCHER_BLANK,           10, 7, 1, { "#d+1#- Joker slot", NULL, NULL, NULL } },
    { VOUCHER_MAGIC_TRICK,     "Magic Trick",     1, -1,                      10, 4, 2, { "#5Playing cards#- can", "be purchased", "from the #5shop#-", NULL } },
    { VOUCHER_ILLUSION,        "Illusion",        2, VOUCHER_MAGIC_TRICK,     10, 4, 3, { "#5Playing cards#- in shop", "may have an #dEnhancement#-,", "#dEdition#-, and/or a #dSeal#-", NULL } },
    { VOUCHER_HIEROGLYPH,      "Hieroglyph",      1, -1,                      10, 5, 2, { "#5-1#- Ante,", "#3-1#- hand each round", NULL, NULL } },
    { VOUCHER_PETROGLYPH,      "Petroglyph",      2, VOUCHER_HIEROGLYPH,      10, 5, 3, { "#5-1#- Ante,", "#2-1#- discard each round", NULL, NULL } },
    { VOUCHER_DIRECTORS_CUT,   "Director's Cut",  1, -1,                      10, 6, 2, { "Reroll Boss Blind", "#51#- time per Ante,", "#4$10#- per roll", NULL } },
    { VOUCHER_RETCON,          "Retcon",          2, VOUCHER_DIRECTORS_CUT,   10, 6, 3, { "Reroll Boss Blind", "unlimited times,", "#4$10#- per roll", NULL } },
    { VOUCHER_PAINT_BRUSH,     "Paint Brush",     1, -1,                      10, 7, 2, { "#5+1#- hand size", NULL, NULL, NULL } },
    { VOUCHER_PALETTE,         "Palette",         2, VOUCHER_PAINT_BRUSH,     10, 7, 3, { "#5+1#- hand size", NULL, NULL, NULL } },
};

void voucher_init_run(struct GameState *state)
{
    for (int i = 0; i < VOUCHER_TYPE_COUNT; i++)
    {
        state->vouchers_owned[i] = false;
    }
    state->boss_rerolled_this_ante = false;
    state->shop.voucher_count = 0;
    state->shop.total_vouchers = 0;
    for (int i = 0; i < MAX_SHOP_VOUCHERS; i++)
    {
        state->shop.vouchers[i].available = false;
        state->shop.vouchers[i].type = -1;
    }
    state->current_ante_voucher = voucher_pick_next(state, NULL, 0);
}

bool voucher_is_owned(const struct GameState *state, int type)
{
    if (type < 0 || type >= VOUCHER_TYPE_COUNT) return false;
    return state->vouchers_owned[type];
}

bool voucher_can_appear(const struct GameState *state, int type)
{
    if (type < 0 || type >= VOUCHER_TYPE_COUNT) return false;
    if (state->vouchers_owned[type]) return false;
    if (challenge_is_banned(challenge_active(), CH_BAN_VOUCHER, type)) return false;

    int prereq = g_voucher_defs[type].prereq;
    if (prereq >= 0 && !state->vouchers_owned[prereq]) return false;

    return true;
}

int voucher_pick_next(const struct GameState *state, const int *excluded, int excluded_count)
{
    int pool[VOUCHER_TYPE_COUNT];
    int pool_count = 0;

    for (int i = 0; i < VOUCHER_TYPE_COUNT; i++)
    {
        if (!voucher_can_appear(state, i)) continue;

        bool skip = false;
        for (int j = 0; j < excluded_count; j++)
        {
            if (excluded[j] == i)
            {
                skip = true;
                break;
            }
        }
        if (!skip)
        {
            pool[pool_count++] = i;
        }
    }

    if (pool_count == 0) return -1;
    return pool[rng_range(RNG_STREAM_VOUCHER, 0, pool_count - 1)];
}

void voucher_shop_enter(struct GameState *state)
{
    state->shop.voucher_count = 0;
    state->shop.total_vouchers = 0;
    for (int i = 0; i < MAX_SHOP_VOUCHERS; i++)
    {
        state->shop.vouchers[i].available = false;
        state->shop.vouchers[i].type = -1;
    }

    if (state->current_ante_voucher >= 0 && voucher_can_appear(state, state->current_ante_voucher))
    {
        state->shop.vouchers[0].available = true;
        state->shop.vouchers[0].type = state->current_ante_voucher;
        state->shop.voucher_count = 1;
        state->shop.total_vouchers = 1;
    }
}

int voucher_add_extra_to_shop(struct GameState *state)
{
    if (state->shop.total_vouchers >= MAX_SHOP_VOUCHERS) return -1;

    int excluded[MAX_SHOP_VOUCHERS];
    int excluded_count = 0;
    for (int i = 0; i < state->shop.total_vouchers; i++)
    {
        if (state->shop.vouchers[i].available && state->shop.vouchers[i].type >= 0)
        {
            excluded[excluded_count++] = state->shop.vouchers[i].type;
        }
    }

    int picked = voucher_pick_next(state, excluded, excluded_count);
    if (picked < 0) return -1;

    int slot = state->shop.total_vouchers++;
    state->shop.vouchers[slot].available = true;
    state->shop.vouchers[slot].type = picked;
    state->shop.voucher_count++;
    return slot;
}

void voucher_on_new_ante(struct GameState *state)
{
    state->boss_rerolled_this_ante = false;
    state->current_ante_voucher = voucher_pick_next(state, NULL, 0);
}

int voucher_buy_price(const struct GameState *state)
{
    return shop_apply_discount(VOUCHER_BASE_COST, voucher_discount_percent(state));
}

bool voucher_redeem(struct GameState *state, int type)
{
    if (type < 0 || type >= VOUCHER_TYPE_COUNT) return false;
    if (state->vouchers_owned[type]) return false;

    state->vouchers_owned[type] = true;
    if (state->current_ante_voucher == type)
    {
        state->current_ante_voucher = -1;
    }

    switch (type)
    {
        case VOUCHER_OVERSTOCK:
        case VOUCHER_OVERSTOCK_PLUS:
            if (state->shop.total_items < MAX_ITEM_TYPES)
            {
                state->shop.total_items += 1;
            }
            break;

        case VOUCHER_REROLL_SURPLUS:
        case VOUCHER_REROLL_GLUT:
            state->shop.reroll_cost = MAX(0, state->shop.reroll_cost - 2);
            break;

        case VOUCHER_CRYSTAL_BALL:
            state->consumable_slots += 1;
            break;

        case VOUCHER_GRABBER:
        case VOUCHER_NACHO_TONG:
            state->total_hands += 1;
            break;

        case VOUCHER_WASTEFUL:
        case VOUCHER_RECYCLOMANCY:
            state->total_discards += 1;
            break;

        case VOUCHER_ANTIMATTER:
            state->joker_slots += 1;
            break;

        case VOUCHER_HIEROGLYPH:
            state->ante = MAX(0, state->ante - 1);
            state->total_hands = MAX(1, state->total_hands - 1);
            break;

        case VOUCHER_PETROGLYPH:
            state->ante = MAX(0, state->ante - 1);
            state->total_discards = MAX(0, state->total_discards - 1);
            break;

        case VOUCHER_PAINT_BRUSH:
        case VOUCHER_PALETTE:
            state->base_hand_size += 1;
            break;

        default:
            // All other vouchers act passively via accessor functions.
            break;
    }

    return true;
}

bool voucher_buy_from_shop(struct GameState *state, int slot_index, bool has_credit_card)
{
    if (slot_index < 0 || slot_index >= state->shop.total_vouchers) return false;
    if (!state->shop.vouchers[slot_index].available) return false;

    int type = state->shop.vouchers[slot_index].type;
    if (type < 0 || type >= VOUCHER_TYPE_COUNT || state->vouchers_owned[type]) return false;

    int price = voucher_buy_price(state);
    int min_wealth = has_credit_card ? -20 : 0;
    if (state->wealth - price < min_wealth) return false;

    state->wealth -= price;
    shop_inflate(state);
    state->shop.vouchers[slot_index].available = false;
    if (state->shop.voucher_count > 0) state->shop.voucher_count--;

    return voucher_redeem(state, type);
}

int voucher_discount_percent(const struct GameState *state)
{
    if (voucher_is_owned(state, VOUCHER_LIQUIDATION)) return 50;
    if (voucher_is_owned(state, VOUCHER_CLEARANCE_SALE)) return 25;
    return 0;
}

int voucher_edition_rate(const struct GameState *state)
{
    if (voucher_is_owned(state, VOUCHER_GLOW_UP)) return 4;
    if (voucher_is_owned(state, VOUCHER_HONE)) return 2;
    return 1;
}

int voucher_poll_joker_edition(const struct GameState *state)
{
    // Exact vanilla poll_edition (common_events.lua):
    //   Negative:    0.3% (unaffected by Hone / Glow Up)
    //   Polychrome:  poll > 1 - 0.006 * mod
    //   Holographic: poll > 1 - 0.02  * mod
    //   Foil:        poll > 1 - 0.04  * mod
    double poll = rng_double(RNG_STREAM_EDITION, 0.0, 1.0);
    double mod = (double)voucher_edition_rate(state);

    if (poll > 1.0 - 0.003) return CARD_EDITION_NEGATIVE;
    if (poll > 1.0 - 0.006 * mod) return CARD_EDITION_POLYCHROME;
    if (poll > 1.0 - 0.02 * mod) return CARD_EDITION_HOLOGRAPHIC;
    if (poll > 1.0 - 0.04 * mod) return CARD_EDITION_FOIL;
    return CARD_EDITION_BASE;
}

int voucher_interest_cap(const struct GameState *state)
{
    if (voucher_is_owned(state, VOUCHER_MONEY_TREE)) return 100;
    if (voucher_is_owned(state, VOUCHER_SEED_MONEY)) return 50;
    return 25;
}

double voucher_tarot_rate(const struct GameState *state)
{
    if (voucher_is_owned(state, VOUCHER_TAROT_TYCOON)) return 32.0;
    if (voucher_is_owned(state, VOUCHER_TAROT_MERCHANT)) return 9.6;
    return 4.0;
}

double voucher_planet_rate(const struct GameState *state)
{
    if (voucher_is_owned(state, VOUCHER_PLANET_TYCOON)) return 32.0;
    if (voucher_is_owned(state, VOUCHER_PLANET_MERCHANT)) return 9.6;
    return 4.0;
}

double voucher_playing_card_rate(const struct GameState *state)
{
    if (voucher_is_owned(state, VOUCHER_MAGIC_TRICK) || voucher_is_owned(state, VOUCHER_ILLUSION))
    {
        return 4.0;
    }
    return 0.0;
}

enum ItemType voucher_roll_shop_item_type(const struct GameState *state, double spectral_rate)
{
    double joker_rate = challenge_shop_jokers_enabled(challenge_active()) ? 20.0 : 0.0;
    double tarot_rate = voucher_tarot_rate(state);
    double planet_rate = voucher_planet_rate(state);
    double card_rate = voucher_playing_card_rate(state);
    if (spectral_rate < 0.0) spectral_rate = 0.0;

    double total = joker_rate + tarot_rate + planet_rate + card_rate + spectral_rate;
    double r = rng_double(RNG_STREAM_OTHER, 0.0, total);

    if (r < joker_rate) return ITEM_TYPE_JOKER;
    r -= joker_rate;
    if (r < tarot_rate) return ITEM_TYPE_TAROT;
    r -= tarot_rate;
    if (r < planet_rate) return ITEM_TYPE_PLANET;
    r -= planet_rate;
    if (r < card_rate) return ITEM_TYPE_CARD;
    return ITEM_TYPE_SPECTRAL;
}

int voucher_shop_card_buy_price(const struct GameState *state, const struct Card *card)
{
    int base = 1 + shop_edition_surcharge(card->edition);
    return shop_apply_discount(base, voucher_discount_percent(state));
}

void voucher_illusion_roll_card(const struct GameState *state, struct Card *card)
{
    if (!voucher_is_owned(state, VOUCHER_ILLUSION)) return;

    // 40% chance for a random enhancement (vanilla: pseudorandom > 0.6)
    if (rng_double(RNG_STREAM_OTHER, 0.0, 1.0) > 0.6)
    {
        card->enhancement = (uint8_t)rng_range(RNG_STREAM_OTHER, 1, CARD_ENHANCEMENT_COUNT - 1);
    }

    // 20% chance for Foil / Holographic / Polychrome (vanilla: 50% / 35% / 15%)
    if (rng_double(RNG_STREAM_EDITION, 0.0, 1.0) > 0.8)
    {
        double e = rng_double(RNG_STREAM_EDITION, 0.0, 1.0);
        if (e < 0.15) card->edition = CARD_EDITION_POLYCHROME;
        else if (e < 0.50) card->edition = CARD_EDITION_HOLOGRAPHIC;
        else card->edition = CARD_EDITION_FOIL;
    }

    // 20% chance for a random Seal (per Illusion card text & brief specification)
    if (rng_double(RNG_STREAM_OTHER, 0.0, 1.0) > 0.8)
    {
        card->seal = (uint8_t)rng_range(RNG_STREAM_OTHER, CARD_SEAL_GOLD, CARD_SEAL_PURPLE);
    }
}

bool voucher_omen_globe_roll(const struct GameState *state)
{
    if (!voucher_is_owned(state, VOUCHER_OMEN_GLOBE)) return false;
    return rng_double(RNG_STREAM_BOOSTER, 0.0, 1.0) > 0.8;
}

static int voucher_poker_hand_to_planet(int poker_hand)
{
    switch (poker_hand)
    {
        case GAME_POKER_HAND_HIGH_CARD:       return PLANET_TYPE_PLUTO;
        case GAME_POKER_HAND_PAIR:            return PLANET_TYPE_MERCURY;
        case GAME_POKER_HAND_TWO_PAIR:        return PLANET_TYPE_URANUS;
        case GAME_POKER_HAND_THREE_OF_A_KIND: return PLANET_TYPE_VENUS;
        case GAME_POKER_HAND_STRAIGHT:        return PLANET_TYPE_SATURN;
        case GAME_POKER_HAND_FLUSH:           return PLANET_TYPE_JUPITER;
        case GAME_POKER_HAND_FULL_HOUSE:      return PLANET_TYPE_EARTH;
        case GAME_POKER_HAND_FOUR_OF_A_KIND:  return PLANET_TYPE_MARS;
        case GAME_POKER_HAND_STRAIGHT_FLUSH:  return PLANET_TYPE_NEPTUNE;
        case GAME_POKER_HAND_FIVE_OF_A_KIND:  return PLANET_TYPE_PLANET_X;
        case GAME_POKER_HAND_FLUSH_HOUSE:     return PLANET_TYPE_CERES;
        case GAME_POKER_HAND_FLUSH_FIVE:      return PLANET_TYPE_ERIS;
        default:                              return -1;
    }
}

int voucher_telescope_planet(const struct GameState *state)
{
    if (!voucher_is_owned(state, VOUCHER_TELESCOPE)) return -1;

    // Vanilla card.lua:1686-1699: iterate from highest hand (Flush Five) down to High Card,
    // strict `>` so ties break toward the higher-ranked poker hand.
    int best_hand = GAME_POKER_HAND_NONE;
    int best_played = 0;

    for (int h = GAME_POKER_HAND_COUNT - 1; h >= GAME_POKER_HAND_HIGH_CARD; h--)
    {
        if (h == GAME_POKER_HAND_FLUSH_FIVE && !state->flush_five_enabled) continue;
        if (h == GAME_POKER_HAND_FLUSH_HOUSE && !state->flush_house_enabled) continue;
        if (h == GAME_POKER_HAND_FIVE_OF_A_KIND && !state->five_of_a_kind_enabled) continue;

        int played = state->stats.poker_hands_played[h];
        if (played > best_played)
        {
            best_played = played;
            best_hand = h;
        }
    }

    if (best_hand == GAME_POKER_HAND_NONE) return -1;
    return voucher_poker_hand_to_planet(best_hand);
}

bool voucher_observatory_matches(const struct GameState *state, int consumable_idx, int poker_hand)
{
    if (!voucher_is_owned(state, VOUCHER_OBSERVATORY)) return false;
    if (poker_hand <= GAME_POKER_HAND_NONE || poker_hand >= GAME_POKER_HAND_COUNT) return false;
    if (consumable_idx < 0 || consumable_idx >= state->consumables.item_count) return false;

    const struct ConsumableItem *item = &state->consumables.items[consumable_idx];
    if (item->type != ITEM_TYPE_PLANET) return false;

    int expected_planet = voucher_poker_hand_to_planet(poker_hand);
    return item->planet.type == expected_planet;
}

bool voucher_can_reroll_boss(const struct GameState *state, bool has_credit_card)
{
    if (state->stage != GAME_STAGE_BLINDS) return false;
    if (!voucher_is_owned(state, VOUCHER_DIRECTORS_CUT) && !voucher_is_owned(state, VOUCHER_RETCON))
    {
        return false;
    }
    if (!voucher_is_owned(state, VOUCHER_RETCON) && state->boss_rerolled_this_ante)
    {
        return false;
    }

    int min_wealth = has_credit_card ? -20 : 0;
    return (state->wealth - VOUCHER_BOSS_REROLL_COST) >= min_wealth;
}

bool voucher_reroll_boss(struct GameState *state, const struct BlindType blind_types[GAME_BLIND_TYPE_COUNT], bool has_credit_card)
{
    if (!voucher_can_reroll_boss(state, has_credit_card)) return false;

    state->wealth -= VOUCHER_BOSS_REROLL_COST;
    state->boss_rerolled_this_ante = true;

    int prev_boss = state->current_blinds[2].type;
    int new_boss = blind_pick_boss(state->blind_state.boss_used, state->ante, blind_types);
    // Avoid rolling the exact same boss if another was picked after pool reset
    if (new_boss == prev_boss)
    {
        new_boss = blind_pick_boss(state->blind_state.boss_used, state->ante, blind_types);
    }
    state->current_blinds[2] = blind_types[new_boss];
    return true;
}
