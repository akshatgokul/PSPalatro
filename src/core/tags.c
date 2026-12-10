#include "tags.h"

// core/tags.c — Blind skipping and all 24 vanilla Balatro Tags.

#include "rng.h"
#include "decks.h"
#include "blinds.h"
#include "vouchers.h"

const struct TagDef g_tag_defs[TAG_TYPE_COUNT] = {
    { TAG_UNCOMMON,    "Uncommon Tag",    1, 0, 0, { "Shop has a free", "#fUncommon#- Joker", NULL } },
    { TAG_RARE,        "Rare Tag",        1, 1, 0, { "Shop has a free", "#gRare#- Joker", NULL } },
    { TAG_NEGATIVE,    "Negative Tag",    2, 2, 0, { "Next base edition shop", "Joker is free and", "becomes #dNegative#-" } },
    { TAG_FOIL,        "Foil Tag",        1, 3, 0, { "Next base edition shop", "Joker is free and", "becomes #dFoil#-" } },
    { TAG_HOLOGRAPHIC, "Holographic Tag", 1, 4, 0, { "Next base edition shop", "Joker is free and", "becomes #dHolographic#-" } },
    { TAG_POLYCHROME,  "Polychrome Tag",  1, 5, 0, { "Next base edition shop", "Joker is free and", "becomes #dPolychrome#-" } },
    { TAG_INVESTMENT,  "Investment Tag",  1, 2, 1, { "After defeating the", "Boss Blind, gain #4$25#-", NULL } },
    { TAG_VOUCHER,     "Voucher Tag",     1, 3, 1, { "Adds one #5Voucher#-", "to the next shop", NULL } },
    { TAG_BOSS,        "Boss Tag",        1, 0, 1, { "Rerolls the", "#5Boss Blind#-", NULL } },
    { TAG_STANDARD,    "Standard Tag",    2, 3, 2, { "Gives a free", "#5Mega Standard Pack#-", NULL } },
    { TAG_CHARM,       "Charm Tag",       1, 0, 2, { "Gives a free", "#5Mega Arcana Pack#-", NULL } },
    { TAG_METEOR,      "Meteor Tag",      2, 2, 2, { "Gives a free", "#5Mega Celestial Pack#-", NULL } },
    { TAG_BUFFOON,     "Buffoon Tag",     2, 4, 2, { "Gives a free", "#5Mega Buffoon Pack#-", NULL } },
    { TAG_HANDY,       "Handy Tag",       2, 1, 3, { "Gives #4$1#- per played", "hand this run", NULL } },
    { TAG_GARBAGE,     "Garbage Tag",     2, 2, 3, { "Gives #4$1#- per unused", "discard this run", NULL } },
    { TAG_ETHEREAL,    "Ethereal Tag",    2, 3, 3, { "Gives a free", "#3Spectral Pack#-", NULL } },
    { TAG_COUPON,      "Coupon Tag",      1, 4, 0, { "Initial cards and booster", "packs in next shop", "are free" } },
    { TAG_DOUBLE,      "Double Tag",      1, 5, 0, { "Gives a copy of the", "next selected #5Tag#-", "(excluding Double Tag)" } },
    { TAG_JUGGLE,      "Juggle Tag",      1, 5, 1, { "#5+3#- hand size", "next round", NULL } },
    { TAG_D6,          "D6 Tag",          1, 5, 3, { "Rerolls in next shop", "start at #4$0#-", NULL } },
    { TAG_TOP_UP,      "Top-up Tag",      2, 4, 1, { "Create up to #52#-", "#eCommon#- Jokers", "(Must have room)" } },
    { TAG_SKIP,        "Speed Tag",       1, 0, 3, { "Gives #4$5#- per skipped", "Blind this run", NULL } },
    { TAG_ORBITAL,     "Orbital Tag",     2, 5, 2, { "Upgrade a poker hand", "by #53 levels#-", NULL } },
    { TAG_ECONOMY,     "Economy Tag",     1, 1, 2, { "Doubles your money", "(Max of #4$40#-)", NULL } },
};

// Planet upgrade deltas per poker hand (vanilla exact) so core/tags.c stays self-contained.
static void tag_level_up_poker_hand(struct GameState *state, int poker_hand, int levels)
{
    static const int add_chips[GAME_POKER_HAND_COUNT] = {
        0,  // NONE
        10, // HIGH_CARD (Pluto)
        15, // PAIR (Mercury)
        20, // TWO_PAIR (Uranus)
        20, // THREE_OF_A_KIND (Venus)
        30, // STRAIGHT (Saturn)
        15, // FLUSH (Jupiter)
        25, // FULL_HOUSE (Earth)
        30, // FOUR_OF_A_KIND (Mars)
        40, // STRAIGHT_FLUSH (Neptune)
        35, // FIVE_OF_A_KIND (Planet X)
        40, // FLUSH_HOUSE (Ceres) — balatro_src/game.lua:1949
        40  // FLUSH_FIVE (Eris) — balatro_src/game.lua:1948
    };
    static const int add_mult[GAME_POKER_HAND_COUNT] = {
        0, // NONE
        1, // HIGH_CARD
        1, // PAIR
        1, // TWO_PAIR
        2, // THREE_OF_A_KIND
        2, // STRAIGHT — balatro_src/game.lua:1955
        2, // FLUSH
        2, // FULL_HOUSE
        3, // FOUR_OF_A_KIND
        3, // STRAIGHT_FLUSH — balatro_src/game.lua:1951
        3, // FIVE_OF_A_KIND
        3, // FLUSH_HOUSE — balatro_src/game.lua:1949
        3  // FLUSH_FIVE — balatro_src/game.lua:1948
    };

    if (poker_hand <= GAME_POKER_HAND_NONE || poker_hand >= GAME_POKER_HAND_COUNT) return;
    if (levels <= 0) return;

    state->poker_hand_base_chips[poker_hand] += add_chips[poker_hand] * levels;
    state->poker_hand_base_mult[poker_hand] += add_mult[poker_hand] * levels;
    state->poker_hand_level[poker_hand] += levels;
}

static int tag_pick_orbital_hand(const struct GameState *state)
{
    int pool[GAME_POKER_HAND_COUNT];
    int count = 0;

    for (int h = GAME_POKER_HAND_HIGH_CARD; h < GAME_POKER_HAND_COUNT; h++)
    {
        if (h == GAME_POKER_HAND_FLUSH_FIVE && !state->flush_five_enabled) continue;
        if (h == GAME_POKER_HAND_FLUSH_HOUSE && !state->flush_house_enabled) continue;
        if (h == GAME_POKER_HAND_FIVE_OF_A_KIND && !state->five_of_a_kind_enabled) continue;
        pool[count++] = h;
    }

    if (count == 0) return GAME_POKER_HAND_HIGH_CARD;
    return pool[rng_range(RNG_STREAM_TAG, 0, count - 1)];
}

static void tag_sync_double_count(struct GameState *state)
{
    int doubles = 0;
    for (int i = 0; i < state->active_tag_count; i++)
    {
        if (state->active_tags[i].type == TAG_DOUBLE) doubles++;
    }
    state->double_tags = doubles;
}

static void tag_remove_at(struct GameState *state, int idx)
{
    if (idx < 0 || idx >= state->active_tag_count) return;
    for (int i = idx + 1; i < state->active_tag_count; i++)
    {
        state->active_tags[i - 1] = state->active_tags[i];
    }
    state->active_tag_count--;
    tag_sync_double_count(state);
}

static void tag_push_pending_pack(struct GameState *state, int type, int size)
{
    if (state->pending_tag_pack_count >= MAX_PENDING_TAG_PACKS) return;
    state->pending_tag_packs[state->pending_tag_pack_count].type = type;
    state->pending_tag_packs[state->pending_tag_pack_count].size = size;
    state->pending_tag_pack_count++;
}

void tag_init_run(struct GameState *state)
{
    state->active_tag_count = 0;
    state->double_tags = 0;
    state->skips = 0;
    state->temp_hand_size_bonus = 0;
    state->shop_d6_active = false;
    state->pending_tag_pack_count = 0;
    tag_roll_ante_blind_tags(state);
}

bool tag_can_appear(int type, int ante)
{
    if (type < 0 || type >= TAG_TYPE_COUNT) return false;
    return ante >= g_tag_defs[type].min_ante && !challenge_is_banned(challenge_active(), CH_BAN_TAG, type);
}

int tag_pick_next(int ante)
{
    int pool[TAG_TYPE_COUNT];
    int count = 0;

    for (int i = 0; i < TAG_TYPE_COUNT; i++)
    {
        if (tag_can_appear(i, ante))
        {
            pool[count++] = i;
        }
    }

    if (count == 0) return TAG_ECONOMY;
    return pool[rng_range(RNG_STREAM_TAG, 0, count - 1)];
}

void tag_roll_ante_blind_tags(struct GameState *state)
{
    for (int i = 0; i < 2; i++)
    {
        int t = tag_pick_next(state->ante);
        state->blind_tags[i].type = t;
        state->blind_tags[i].orbital_hand = (t == TAG_ORBITAL) ? tag_pick_orbital_hand(state) : GAME_POKER_HAND_NONE;
    }
}

void tag_add(struct GameState *state, int type, int orbital_hand)
{
    if (type < 0 || type >= TAG_TYPE_COUNT) return;
    if (type == TAG_ORBITAL && orbital_hand <= GAME_POKER_HAND_NONE)
    {
        orbital_hand = tag_pick_orbital_hand(state);
    }

    int extra_copies = 0;
    if (type != TAG_DOUBLE)
    {
        // Consume all queued Double Tags: each duplicates this newly added tag
        int write_idx = 0;
        for (int i = 0; i < state->active_tag_count; i++)
        {
            if (state->active_tags[i].type == TAG_DOUBLE)
            {
                extra_copies++;
            }
            else
            {
                state->active_tags[write_idx++] = state->active_tags[i];
            }
        }
        state->active_tag_count = write_idx;
    }

    int total_to_add = 1 + extra_copies;
    for (int c = 0; c < total_to_add; c++)
    {
        if (state->active_tag_count >= MAX_ACTIVE_TAGS) break;
        state->active_tags[state->active_tag_count].type = type;
        state->active_tags[state->active_tag_count].orbital_hand = orbital_hand;
        state->active_tag_count++;
    }

    tag_sync_double_count(state);
}

void tag_resolve_immediate(struct GameState *state,
                           const struct BlindType blind_types[GAME_BLIND_TYPE_COUNT],
                           struct TagActionResult *out_result)
{
    struct TagActionResult local;
    memset(&local, 0, sizeof(local));

    int i = 0;
    while (i < state->active_tag_count)
    {
        struct ActiveTag tag = state->active_tags[i];
        bool consumed = true;

        switch (tag.type)
        {
            case TAG_HANDY:
            {
                int gain = MAX(0, state->stats.hands_played_total);
                state->wealth += gain;
                local.money_gained += gain;
                break;
            }
            case TAG_GARBAGE:
            {
                int gain = MAX(0, state->stats.unused_discards_total);
                state->wealth += gain;
                local.money_gained += gain;
                break;
            }
            case TAG_SKIP:
            {
                int gain = TAG_SKIP_MONEY_PER_SKIP * MAX(0, state->skips);
                state->wealth += gain;
                local.money_gained += gain;
                break;
            }
            case TAG_ECONOMY:
            {
                int gain = CLAMP(state->wealth, 0, TAG_ECONOMY_MAX_GAIN);
                state->wealth += gain;
                local.money_gained += gain;
                break;
            }
            case TAG_ORBITAL:
            {
                int hand = tag.orbital_hand;
                if (hand <= GAME_POKER_HAND_NONE || hand >= GAME_POKER_HAND_COUNT)
                {
                    hand = tag_pick_orbital_hand(state);
                }
                tag_level_up_poker_hand(state, hand, TAG_ORBITAL_LEVELS);
                local.orbital_upgrades++;
                break;
            }
            case TAG_TOP_UP:
            {
                local.top_up_jokers_to_create += 2;
                break;
            }
            case TAG_BOSS:
            {
                if (blind_types != NULL)
                {
                    int prev_boss = state->current_blinds[2].type;
                    int new_boss = blind_pick_boss(state->blind_state.boss_used, state->ante, blind_types);
                    if (new_boss == prev_boss)
                    {
                        new_boss = blind_pick_boss(state->blind_state.boss_used, state->ante, blind_types);
                    }
                    state->current_blinds[2] = blind_types[new_boss];
                }
                local.boss_rerolls++;
                break;
            }
            case TAG_STANDARD:
            {
                tag_push_pending_pack(state, BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_MEGA);
                local.packs_queued++;
                break;
            }
            case TAG_CHARM:
            {
                tag_push_pending_pack(state, BOOSTER_PACK_TYPE_ARCANA, BOOSTER_PACK_SIZE_MEGA);
                local.packs_queued++;
                break;
            }
            case TAG_METEOR:
            {
                tag_push_pending_pack(state, BOOSTER_PACK_TYPE_CELESTIAL, BOOSTER_PACK_SIZE_MEGA);
                local.packs_queued++;
                break;
            }
            case TAG_BUFFOON:
            {
                tag_push_pending_pack(state, BOOSTER_PACK_TYPE_BUFFOON, BOOSTER_PACK_SIZE_MEGA);
                local.packs_queued++;
                break;
            }
            case TAG_ETHEREAL:
            {
                tag_push_pending_pack(state, BOOSTER_PACK_TYPE_SPECTRAL, BOOSTER_PACK_SIZE_NORMAL);
                local.packs_queued++;
                break;
            }
            default:
                consumed = false;
                break;
        }

        if (consumed)
        {
            tag_remove_at(state, i);
        }
        else
        {
            i++;
        }
    }

    if (out_result != NULL)
    {
        *out_result = local;
    }
}

bool tag_can_skip_blind(const struct GameState *state)
{
    return state->stage == GAME_STAGE_BLINDS &&
           (state->blind == GAME_BLIND_SMALL || state->blind == GAME_BLIND_LARGE);
}

bool tag_skip_blind(struct GameState *state,
                    const struct BlindType blind_types[GAME_BLIND_TYPE_COUNT],
                    struct TagActionResult *out_result)
{
    if (!tag_can_skip_blind(state)) return false;

    int idx = state->blind; // 0 = Small, 1 = Big
    struct ActiveTag chosen = state->blind_tags[idx];

    state->skips++;
    state->blind++;

    // Keep any held Throwback jokers synced (for hints and scoring)
    int tb_mult = tag_throwback_mult_x100(state->skips);
    for (int i = 0; i < state->jokers.joker_count; i++)
    {
        if (state->jokers.jokers[i].type == JOKER_TYPE_THROWBACK)
        {
            state->jokers.jokers[i].param1 = tb_mult;
        }
    }

    tag_add(state, chosen.type, chosen.orbital_hand);
    tag_resolve_immediate(state, blind_types, out_result);
    return true;
}

int tag_throwback_mult_x100(int skips)
{
    if (skips < 0) skips = 0;
    return 100 + 25 * skips;
}

void tag_on_round_start(struct GameState *state)
{
    int i = 0;
    while (i < state->active_tag_count)
    {
        if (state->active_tags[i].type == TAG_JUGGLE)
        {
            state->temp_hand_size_bonus += TAG_JUGGLE_HAND_BONUS;
            tag_remove_at(state, i);
        }
        else
        {
            i++;
        }
    }
}

void tag_on_round_end(struct GameState *state)
{
    state->temp_hand_size_bonus = 0;
}

int tag_on_boss_defeat_cashout(struct GameState *state, bool is_boss)
{
    if (!is_boss) return 0;

    int total = 0;
    int i = 0;
    while (i < state->active_tag_count)
    {
        if (state->active_tags[i].type == TAG_INVESTMENT)
        {
            total += TAG_INVESTMENT_REWARD;
            tag_remove_at(state, i);
        }
        else
        {
            i++;
        }
    }
    return total;
}

void tag_on_shop_start(struct GameState *state)
{
    state->shop_d6_active = false;

    // Consume at most 1 D6 Tag for this shop
    for (int i = 0; i < state->active_tag_count; i++)
    {
        if (state->active_tags[i].type == TAG_D6)
        {
            state->shop_d6_active = true;
            tag_remove_at(state, i);
            break;
        }
    }

    // Consume all Voucher Tags: each adds one extra voucher slot to this shop
    int i = 0;
    while (i < state->active_tag_count)
    {
        if (state->active_tags[i].type == TAG_VOUCHER)
        {
            voucher_add_extra_to_shop(state);
            tag_remove_at(state, i);
        }
        else
        {
            i++;
        }
    }
}

int tag_consume_store_joker_create(struct GameState *state)
{
    for (int i = 0; i < state->active_tag_count; i++)
    {
        if (state->active_tags[i].type == TAG_UNCOMMON)
        {
            tag_remove_at(state, i);
            return JOKER_RARITY_UNCOMMON;
        }
        if (state->active_tags[i].type == TAG_RARE)
        {
            tag_remove_at(state, i);
            return JOKER_RARITY_RARE;
        }
    }
    return -1;
}

bool tag_consume_store_joker_modify(struct GameState *state, struct Joker *joker, bool *free_override)
{
    if (joker->edition != CARD_EDITION_BASE) return false;

    for (int i = 0; i < state->active_tag_count; i++)
    {
        int new_ed = -1;
        switch (state->active_tags[i].type)
        {
            case TAG_FOIL:        new_ed = CARD_EDITION_FOIL;        break;
            case TAG_HOLOGRAPHIC: new_ed = CARD_EDITION_HOLOGRAPHIC; break;
            case TAG_POLYCHROME:  new_ed = CARD_EDITION_POLYCHROME;  break;
            case TAG_NEGATIVE:    new_ed = CARD_EDITION_NEGATIVE;    break;
            default: break;
        }
        if (new_ed >= 0)
        {
            joker->edition = (uint8_t)new_ed;
            if (free_override != NULL) *free_override = true;
            tag_remove_at(state, i);
            return true;
        }
    }

    return false;
}

bool tag_on_shop_final_pass(struct GameState *state)
{
    for (int i = 0; i < state->active_tag_count; i++)
    {
        if (state->active_tags[i].type == TAG_COUPON)
        {
            for (int s = 0; s < state->shop.total_items; s++)
            {
                if (state->shop.items[s].available)
                {
                    state->shop.items[s].free_override = true;
                }
            }
            for (int b = 0; b < state->shop.total_boosters; b++)
            {
                if (state->shop.boosters[b].available)
                {
                    state->shop.boosters[b].free_override = true;
                }
            }
            tag_remove_at(state, i);
            return true;
        }
    }
    return false;
}

bool tag_pop_pending_pack(struct GameState *state, int *out_type, int *out_size)
{
    if (state->pending_tag_pack_count <= 0) return false;

    if (out_type != NULL) *out_type = state->pending_tag_packs[0].type;
    if (out_size != NULL) *out_size = state->pending_tag_packs[0].size;

    for (int i = 1; i < state->pending_tag_pack_count; i++)
    {
        state->pending_tag_packs[i - 1] = state->pending_tag_packs[i];
    }
    state->pending_tag_pack_count--;
    return true;
}
