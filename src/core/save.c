#include "save.h"
#include "challenges.h"

// core/save.c — little-endian binary dump of the portable run state.

#include <stdio.h>
#include <string.h>

static const char SAVE_MAGIC[8] = { 'P', 'S', 'P', 'L', 'A', 'T', 'R', 'O' };

// ---------- low-level cursor IO ----------

typedef struct
{
    uint8_t *buf;
    size_t size;
    size_t pos;
    bool overflow;
} SaveCursor;

// buf == NULL is a dry run: only counts bytes (save_serialized_size runs the real writer, so it cannot drift)
static void cur_w8(SaveCursor *c, uint8_t v)
{
    if (c->buf == NULL) { c->pos++; return; }
    if (c->pos + 1 > c->size) { c->overflow = true; return; }
    c->buf[c->pos++] = v;
}

static void cur_w16(SaveCursor *c, uint16_t v)
{
    cur_w8(c, (uint8_t)v);
    cur_w8(c, (uint8_t)(v >> 8));
}

static void cur_w32(SaveCursor *c, uint32_t v)
{
    for (int i = 0; i < 4; i++) cur_w8(c, (uint8_t)(v >> (8 * i)));
}

static void cur_w64(SaveCursor *c, uint64_t v)
{
    for (int i = 0; i < 8; i++) cur_w8(c, (uint8_t)(v >> (8 * i)));
}

static void cur_wdbl(SaveCursor *c, double v)
{
    // IEEE-754 little-endian (PSP allegrex and host x86 are both LE)
    uint64_t bits;
    memcpy(&bits, &v, sizeof(bits));
    cur_w64(c, bits);
}

static void cur_wstr(SaveCursor *c, const char *s, int max_len)
{
    // fixed-width: length byte + (max_len - 1) content bytes (zero padded)
    int len = 0;
    while (len < max_len - 1 && s[len] != '\0') len++;
    cur_w8(c, (uint8_t)len);
    for (int i = 0; i < max_len - 1; i++)
    {
        cur_w8(c, i < len ? (uint8_t)s[i] : 0);
    }
}

static bool cur_r8(SaveCursor *c, uint8_t *v)
{
    if (c->pos + 1 > c->size) { c->overflow = true; return false; }
    *v = c->buf[c->pos++];
    return true;
}

static bool cur_r16(SaveCursor *c, uint16_t *v)
{
    uint8_t lo, hi;
    if (!cur_r8(c, &lo) || !cur_r8(c, &hi)) return false;
    *v = (uint16_t)(lo | (hi << 8));
    return true;
}

static bool cur_r32(SaveCursor *c, uint32_t *v)
{
    uint8_t b[4];
    for (int i = 0; i < 4; i++)
    {
        if (!cur_r8(c, &b[i])) return false;
    }
    *v = (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
    return true;
}

static bool cur_r64(SaveCursor *c, uint64_t *v)
{
    uint32_t lo, hi;
    if (!cur_r32(c, &lo)) return false;
    if (!cur_r32(c, &hi)) return false;
    *v = (uint64_t)lo | ((uint64_t)hi << 32);
    return true;
}

static bool cur_rdbl(SaveCursor *c, double *v)
{
    uint64_t bits;
    if (!cur_r64(c, &bits)) return false;
    memcpy(v, &bits, sizeof(*v));
    return true;
}

static bool cur_rstr(SaveCursor *c, char *s, int max_len)
{
    uint8_t len;
    if (!cur_r8(c, &len)) return false;
    if (len > max_len - 1) return false;
    for (int i = 0; i < max_len - 1; i++)
    {
        uint8_t b;
        if (!cur_r8(c, &b)) return false;
        s[i] = i < len ? (char)b : '\0';
    }
    s[len] = '\0';
    return true;
}

// ---------- FNV-1a checksum ----------

uint32_t save_checksum(const uint8_t *data, size_t len)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < len; i++)
    {
        hash ^= data[i];
        hash *= 16777619u;
    }
    return hash;
}

// ---------- payload size ----------

static int save_active_tag_count(const struct GameState *state)
{
    if (state->active_tag_count < 0) return 0;
    return state->active_tag_count > MAX_ACTIVE_TAGS ? MAX_ACTIVE_TAGS : state->active_tag_count;
}

static void write_payload(SaveCursor *c, const struct GameState *state);

size_t save_serialized_size(const struct GameState *state)
{
    SaveCursor dry = { NULL, 0, 0, false };
    write_payload(&dry, state);
    return 8 + 4 + dry.pos + 4;                    // magic + version + payload + checksum
}

// ---------- serialize ----------

static void write_card(SaveCursor *c, const struct Card *card)
{
    cur_w8(c, card->rank);
    cur_w8(c, card->suit);
    cur_w8(c, (uint8_t)(card->extra_chips & 0xFF));
    cur_w8(c, (uint8_t)((card->extra_chips >> 8) & 0xFF));
    cur_w8(c, card->enhancement);
    cur_w8(c, card->edition);
    cur_w8(c, card->seal);
    cur_w8(c, card->selected ? 1 : 0);
    cur_w8(c, (uint8_t)((card->played_this_ante ? 1 : 0) | (card->perma_debuff ? 2 : 0)));   // bit 1: Double or Nothing
}

static bool read_card(SaveCursor *c, struct Card *card)
{
    uint8_t lo, hi;
    if (!cur_r8(c, &card->rank)) return false;
    if (!cur_r8(c, &card->suit)) return false;
    if (!cur_r8(c, &lo)) return false;
    if (!cur_r8(c, &hi)) return false;
    card->extra_chips = (uint16_t)(lo | (hi << 8));
    if (!cur_r8(c, &card->enhancement)) return false;
    if (!cur_r8(c, &card->edition)) return false;
    if (!cur_r8(c, &card->seal)) return false;
    uint8_t selected, played_this_ante;
    if (!cur_r8(c, &selected)) return false;
    if (!cur_r8(c, &played_this_ante)) return false;
    card->selected = selected != 0;
    card->played_this_ante = (played_this_ante & 1) != 0;
    card->perma_debuff = (played_this_ante & 2) != 0;
    card->debuffed = card->perma_debuff;
    card->face_down = false;
    card->forced_selection = false;
    return true;
}

// these index name/hint/sprite tables, so a checksum-valid file must not carry other values
static bool card_fields_valid(const struct Card *card)
{
    return card->rank < CARD_RANK_COUNT && card->suit < 4 && card->enhancement < CARD_ENHANCEMENT_COUNT &&
           card->edition < CARD_EDITION_COUNT && card->seal <= CARD_SEAL_PURPLE;
}

static bool in_range(int v, int lo, int hi_exclusive)
{
    return v >= lo && v < hi_exclusive;
}

static int card_index_of(const struct GameState *state, const struct Card *card)
{
    if (card == NULL) return -1;
    if (card < state->all_cards.cards ||
        card >= state->all_cards.cards + state->all_cards.card_count) return -1;
    return (int)(card - state->all_cards.cards);
}

static struct Card *card_at(struct GameState *state, int index)
{
    if (index < 0 || index >= state->all_cards.card_count) return NULL;
    return &state->all_cards.cards[index];
}

// v6 payload, unchanged byte for byte
static void write_core(SaveCursor *c, const struct GameState *state)
{
    uint64_t rng_states[RNG_STREAM_COUNT];
    rng_get_state(rng_states);

    cur_wstr(c, rng_get_seed(), 16);

    for (int i = 0; i < RNG_STREAM_COUNT; i++)
    {
        cur_w64(c, rng_states[i]);
    }

    cur_w32(c, (uint32_t)state->ante);
    cur_w32(c, (uint32_t)state->blind);
    cur_w32(c, (uint32_t)state->round);
    cur_w32(c, (uint32_t)state->total_hands);
    cur_w32(c, (uint32_t)state->total_discards);
    cur_w32(c, (uint32_t)state->wealth);
    cur_w32(c, (uint32_t)state->joker_slots);
    cur_w32(c, (uint32_t)state->consumable_slots);
    cur_w32(c, (uint32_t)state->base_hand_size);
    cur_w32(c, (uint32_t)state->ante_score_scaling);
    cur_w32(c, (uint32_t)state->run_hand_size_modifier);
    cur_w32(c, (uint32_t)state->ectoplasm_uses);
    cur_w32(c, (uint32_t)state->double_tags);
    cur_w32(c, (uint32_t)state->jokers.joker_count);
    cur_w32(c, (uint32_t)state->jokers.negative_count);
    cur_w32(c, (uint32_t)state->consumables.item_count);
    cur_w32(c, (uint32_t)state->all_cards.card_count);

    for (int i = 0; i < GAME_POKER_HAND_COUNT; i++)
    {
        cur_w32(c, (uint32_t)state->poker_hand_base_chips[i]);
        cur_w32(c, (uint32_t)state->poker_hand_base_mult[i]);
        cur_w32(c, (uint32_t)state->poker_hand_level[i]);
    }

    for (int i = 0; i < state->jokers.joker_count && i < MAX_JOKERS; i++)
    {
        const struct Joker *joker = &state->jokers.jokers[i];
        cur_w8(c, joker->type);
        cur_w8(c, joker->edition);
        cur_w32(c, (uint32_t)joker->param1);
        cur_w32(c, (uint32_t)joker->param2);
        cur_w32(c, (uint32_t)joker->value);
        cur_w32(c, (uint32_t)joker->sell_bonus);
    }

    for (int i = 0; i < state->consumables.item_count && i < MAX_CONSUMABLES; i++)
    {
        cur_w32(c, (uint32_t)state->consumables.items[i].type);
        cur_w8(c, state->consumables.items[i].planet.type);
        cur_w32(c, (uint32_t)state->consumables.items[i].planet.edition);
        cur_w32(c, (uint32_t)state->consumables.items[i].planet.sell_bonus);
        cur_w8(c, state->consumables.items[i].tarot.type);
        cur_w32(c, (uint32_t)state->consumables.items[i].tarot.edition);
        cur_w32(c, (uint32_t)state->consumables.items[i].tarot.sell_bonus);
        cur_w8(c, state->consumables.items[i].spectral.type);
        cur_w32(c, (uint32_t)state->consumables.items[i].spectral.edition);
        cur_w32(c, (uint32_t)state->consumables.items[i].spectral.sell_bonus);
    }

    for (int i = 0; i < state->all_cards.card_count && i < MAX_CARDS; i++)
    {
        write_card(c, &state->all_cards.cards[i]);
    }

    cur_w32(c, (uint32_t)state->full_deck.card_count);
    for (int i = 0; i < state->full_deck.card_count && i < MAX_CARDS; i++)
    {
        cur_w32(c, (uint32_t)card_index_of(state, state->full_deck.cards[i]));
    }

    cur_w32(c, (uint32_t)state->current_deck.card_count);
    for (int i = 0; i < state->current_deck.card_count && i < MAX_CARDS; i++)
    {
        cur_w32(c, (uint32_t)card_index_of(state, state->current_deck.cards[i]));
    }

    cur_w32(c, (uint32_t)state->last_used_consumable_item_type);
    cur_w32(c, (uint32_t)state->last_used_consumable_tarot_planet_type);

    cur_w32(c, (uint32_t)state->stats.cards_played);
    cur_w32(c, (uint32_t)state->stats.cards_discarded);
    cur_wdbl(c, state->stats.max_score);
    cur_w32(c, (uint32_t)state->stats.most_played_poker_hand);
    cur_w32(c, (uint32_t)state->stats.cards_purchased);
    cur_w32(c, (uint32_t)state->stats.times_rerolled);
    for (int i = 0; i < GAME_POKER_HAND_COUNT; i++)
    {
        cur_w32(c, (uint32_t)state->stats.poker_hands_played[i]);
    }

    cur_w8(c, state->flush_five_enabled ? 1 : 0);
    cur_w8(c, state->flush_house_enabled ? 1 : 0);
    cur_w8(c, state->five_of_a_kind_enabled ? 1 : 0);
    cur_w32(c, (uint32_t)state->stage);
    cur_w32(c, (uint32_t)state->sub_stage);
    for (int i = 0; i < GAME_BLIND_TYPE_COUNT; i++)
    {
        cur_w8(c, state->blind_state.boss_used[i] ? 1 : 0);
    }

    for (int i = 0; i < state->jokers.joker_count && i < MAX_JOKERS; i++)
    {
        const struct Joker *joker = &state->jokers.jokers[i];
        cur_w8(c, (uint8_t)((joker->eternal ? 1 : 0) | (joker->perishable ? 2 : 0) | (joker->rental ? 4 : 0) | (joker->pinned ? 8 : 0)));
        cur_w8(c, (uint8_t)joker->perish_tally);
    }

    cur_w8(c, (uint8_t)state->selected_deck);
    cur_w8(c, (uint8_t)state->selected_stake);
    cur_w8(c, state->endless ? 1 : 0);
    cur_w8(c, state->boss_rerolled_this_ante ? 1 : 0);
    for (int i = 0; i < VOUCHER_TYPE_COUNT; i++)
    {
        cur_w8(c, state->vouchers_owned[i] ? 1 : 0);
    }
    cur_w32(c, (uint32_t)state->current_ante_voucher);
    cur_w32(c, (uint32_t)state->skips);
    cur_w32(c, (uint32_t)state->temp_hand_size_bonus);
    for (int i = 0; i < 2; i++)
    {
        cur_w32(c, (uint32_t)state->blind_tags[i].type);
        cur_w32(c, (uint32_t)state->blind_tags[i].orbital_hand);
    }
    cur_w32(c, (uint32_t)save_active_tag_count(state));
    for (int i = 0; i < save_active_tag_count(state); i++)
    {
        cur_w32(c, (uint32_t)state->active_tags[i].type);
        cur_w32(c, (uint32_t)state->active_tags[i].orbital_hand);
    }
    cur_w32(c, (uint32_t)state->stats.hands_played_total);
    cur_w32(c, (uint32_t)state->stats.unused_discards_total);
    cur_w32(c, (uint32_t)state->shop.total_items);
    cur_w32(c, (uint32_t)state->shop.reroll_cost);
    cur_w32(c, (uint32_t)state->current_blinds[2].type);
    cur_w8(c, state->joker_pool_flags);
}

// ---------- v7 extension ----------

static void write_joker_full(SaveCursor *c, const struct Joker *j)
{
    cur_w8(c, j->type);
    cur_w8(c, j->edition);
    cur_w32(c, (uint32_t)j->param1);
    cur_w32(c, (uint32_t)j->param2);
    cur_w32(c, (uint32_t)j->value);
    cur_w32(c, (uint32_t)j->sell_bonus);
    cur_w32(c, (uint32_t)j->perish_tally);
    cur_w8(c, (uint8_t)((j->eternal ? 1 : 0) | (j->perishable ? 2 : 0) | (j->rental ? 4 : 0) |
                        (j->debuffed ? 8 : 0) | (j->face_down ? 16 : 0)));
}

static bool read_joker_full(SaveCursor *c, struct Joker *j)
{
    uint32_t v;
    uint8_t flags;
    if (!cur_r8(c, &j->type) || !cur_r8(c, &j->edition)) return false;
    if (j->edition >= CARD_EDITION_COUNT) return false;
    if (!cur_r32(c, &v)) return false;
    j->param1 = (int)v;
    if (!cur_r32(c, &v)) return false;
    j->param2 = (int)v;
    if (!cur_r32(c, &v)) return false;
    j->value = (int)v;
    if (!cur_r32(c, &v)) return false;
    j->sell_bonus = (int)v;
    if (!cur_r32(c, &v)) return false;
    j->perish_tally = (int)v;
    if (!cur_r8(c, &flags)) return false;
    j->eternal = (flags & 1) != 0;
    j->perishable = (flags & 2) != 0;
    j->rental = (flags & 4) != 0;
    j->debuffed = (flags & 8) != 0;
    j->face_down = (flags & 16) != 0;
    return j->type < JOKER_TYPE_COUNT;
}

static void write_card_full(SaveCursor *c, const struct Card *card)
{
    write_card(c, card);
    cur_w8(c, (uint8_t)((card->debuffed ? 1 : 0) | (card->face_down ? 2 : 0) | (card->forced_selection ? 4 : 0)));
}

static bool read_card_flags(SaveCursor *c, struct Card *card)
{
    uint8_t flags;
    if (!cur_r8(c, &flags)) return false;
    card->debuffed = (flags & 1) != 0;
    card->face_down = (flags & 2) != 0;
    card->forced_selection = (flags & 4) != 0;
    return true;
}

static void write_index_list(SaveCursor *c, const struct GameState *state, struct Card *const *cards, int count)
{
    if (count > MAX_CARDS) count = MAX_CARDS;
    if (count < 0) count = 0;
    cur_w16(c, (uint16_t)count);
    for (int i = 0; i < count; i++) cur_w16(c, (uint16_t)card_index_of(state, cards[i]));
}

static bool read_index_list(SaveCursor *c, struct GameState *state, struct CardReferences *refs)
{
    uint16_t count, index;
    if (!cur_r16(c, &count) || count > MAX_CARDS) return false;
    refs->card_count = count;
    for (int i = 0; i < count; i++)
    {
        if (!cur_r16(c, &index)) return false;
        refs->cards[i] = card_at(state, index);
        if (refs->cards[i] == NULL) return false;
    }
    return true;
}

static void write_item(SaveCursor *c, const struct Item *item)
{
    cur_w8(c, (uint8_t)((item->available ? 1 : 0) | (item->free_override ? 2 : 0)));
    cur_w8(c, (uint8_t)item->type);
    switch (item->type)
    {
        case ITEM_TYPE_JOKER:    write_joker_full(c, &item->info.joker); break;
        case ITEM_TYPE_CARD:     write_card_full(c, &item->info.card); break;
        case ITEM_TYPE_PLANET:   cur_w8(c, item->info.planet.type); cur_w32(c, (uint32_t)item->info.planet.edition); cur_w32(c, (uint32_t)item->info.planet.sell_bonus); break;
        case ITEM_TYPE_TAROT:    cur_w8(c, item->info.tarot.type); cur_w32(c, (uint32_t)item->info.tarot.edition); cur_w32(c, (uint32_t)item->info.tarot.sell_bonus); break;
        case ITEM_TYPE_SPECTRAL: cur_w8(c, item->info.spectral.type); cur_w32(c, (uint32_t)item->info.spectral.edition); cur_w32(c, (uint32_t)item->info.spectral.sell_bonus); break;
    }
}

static bool read_item(SaveCursor *c, struct Item *item)
{
    uint8_t flags, type, t8;
    uint32_t v;
    if (!cur_r8(c, &flags) || !cur_r8(c, &type)) return false;
    memset(item, 0, sizeof(*item));
    item->available = (flags & 1) != 0;
    item->free_override = (flags & 2) != 0;
    if (type > ITEM_TYPE_SPECTRAL) return false;
    item->type = (enum ItemType)type;
    switch (item->type)
    {
        case ITEM_TYPE_JOKER: return read_joker_full(c, &item->info.joker);
        case ITEM_TYPE_CARD:
            if (!read_card(c, &item->info.card) || !read_card_flags(c, &item->info.card)) return false;
            return card_fields_valid(&item->info.card);
        case ITEM_TYPE_PLANET:
            if (!cur_r8(c, &t8)) return false;
            item->info.planet.type = t8;
            if (!cur_r32(c, &v)) return false;
            item->info.planet.edition = (int)v;
            if (!cur_r32(c, &v)) return false;
            item->info.planet.sell_bonus = (int)v;
            return t8 < PLANET_TYPE_COUNT && (unsigned)item->info.planet.edition < CARD_EDITION_COUNT;
        case ITEM_TYPE_TAROT:
            if (!cur_r8(c, &t8)) return false;
            item->info.tarot.type = t8;
            if (!cur_r32(c, &v)) return false;
            item->info.tarot.edition = (int)v;
            if (!cur_r32(c, &v)) return false;
            item->info.tarot.sell_bonus = (int)v;
            return t8 < TAROT_TYPE_COUNT && (unsigned)item->info.tarot.edition < CARD_EDITION_COUNT;
        case ITEM_TYPE_SPECTRAL:
            if (!cur_r8(c, &t8)) return false;
            item->info.spectral.type = t8;
            if (!cur_r32(c, &v)) return false;
            item->info.spectral.edition = (int)v;
            if (!cur_r32(c, &v)) return false;
            item->info.spectral.sell_bonus = (int)v;
            return t8 < SPECTRAL_TYPE_COUNT && (unsigned)item->info.spectral.edition < CARD_EDITION_COUNT;
    }
    return false;
}

static void write_live_round(SaveCursor *c, const struct GameState *state)
{
    cur_wdbl(c, state->score);
    cur_w32(c, (uint32_t)state->current_hands);
    cur_w32(c, (uint32_t)state->current_discards);
    cur_w32(c, (uint32_t)state->hands_played_in_round);
    cur_w32(c, (uint32_t)state->discards_used_in_round);
    for (int i = 0; i < GAME_POKER_HAND_COUNT; i++) cur_w32(c, (uint32_t)state->poker_hands_played_this_round[i]);
    cur_w32(c, (uint32_t)state->selected_cards_count);
    cur_w32(c, (uint32_t)state->current_poker_hand);
    cur_wdbl(c, state->current_base_chips);
    cur_wdbl(c, state->current_base_mult);
    cur_w8(c, state->first_hand_drawn ? 1 : 0);
    cur_w8(c, (uint8_t)state->sort_criteria);

    const struct BlindState *b = &state->blind_state;
    cur_w8(c, (uint8_t)((b->disabled ? 1 : 0) | (b->triggered ? 2 : 0) | (b->prepped ? 4 : 0) | (b->manacle_active ? 8 : 0)));
    cur_w32(c, b->eye_hands_played_mask);
    cur_w32(c, (uint32_t)b->mouth_only_hand);
    cur_w32(c, (uint32_t)b->ox_most_played_hand);
    cur_w32(c, (uint32_t)b->discards_sub);
    cur_w32(c, (uint32_t)b->hands_sub);
    cur_wdbl(c, b->chip_target_mult);

    for (int i = 0; i < state->all_cards.card_count && i < MAX_CARDS; i++)
    {
        const struct Card *card = &state->all_cards.cards[i];
        cur_w8(c, (uint8_t)((card->debuffed ? 1 : 0) | (card->face_down ? 2 : 0) | (card->forced_selection ? 4 : 0)));
    }
    for (int i = 0; i < state->jokers.joker_count && i < MAX_JOKERS; i++)
    {
        const struct Joker *j = &state->jokers.jokers[i];
        cur_w8(c, (uint8_t)((j->debuffed ? 1 : 0) | (j->face_down ? 2 : 0)));
    }
    write_index_list(c, state, state->hand.cards, state->hand.card_count);
}

static void write_live_shop(SaveCursor *c, const struct GameState *state)
{
    cur_w32(c, (uint32_t)state->shop.rerolls);
    cur_w32(c, (uint32_t)state->shop.item_count);
    cur_w32(c, (uint32_t)state->shop.booster_count);
    cur_w32(c, (uint32_t)state->shop.voucher_count);
    int boosters = CLAMP(state->shop.total_boosters, 0, MAX_BOOSTERS);
    int vouchers = CLAMP(state->shop.total_vouchers, 0, MAX_SHOP_VOUCHERS);
    cur_w32(c, (uint32_t)boosters);
    cur_w32(c, (uint32_t)vouchers);
    for (int i = 0; i < state->shop.total_items && i < MAX_ITEM_TYPES; i++) write_item(c, &state->shop.items[i]);
    for (int i = 0; i < boosters; i++)
    {
        const struct BoosterPack *p = &state->shop.boosters[i].booster;
        cur_w8(c, (uint8_t)((state->shop.boosters[i].available ? 1 : 0) | (state->shop.boosters[i].free_override ? 2 : 0)));
        cur_w8(c, (uint8_t)p->type);
        cur_w8(c, (uint8_t)p->size);
        cur_w8(c, (uint8_t)p->image);
    }
    for (int i = 0; i < vouchers; i++)
    {
        cur_w8(c, state->shop.vouchers[i].available ? 1 : 0);
        cur_w32(c, (uint32_t)state->shop.vouchers[i].type);
    }
}

static void write_ext(SaveCursor *c, const struct GameState *state)
{
    cur_w8(c, state->snapshot_live ? 1 : 0);
    int packs = CLAMP(state->pending_tag_pack_count, 0, MAX_PENDING_TAG_PACKS);
    cur_w8(c, (uint8_t)packs);
    for (int i = 0; i < packs; i++)
    {
        cur_w8(c, (uint8_t)state->pending_tag_packs[i].type);
        cur_w8(c, (uint8_t)state->pending_tag_packs[i].size);
    }
    // d6 byte: bit 0 = D6 tag, bits 1-7 = challenge index + 1 (0 = none; old saves read as no challenge, no version bump)
    int ch = (state->challenge >= 0 && state->challenge < 127) ? state->challenge + 1 : 0;
    cur_w8(c, (uint8_t)((state->shop_d6_active ? 1 : 0) | (ch << 1)));
    if (!state->snapshot_live) return;
    if (state->stage == GAME_STAGE_INGAME) write_live_round(c, state);
    else if (state->stage == GAME_STAGE_SHOP) write_live_shop(c, state);
}

static void write_payload(SaveCursor *c, const struct GameState *state)
{
    write_core(c, state);
    write_ext(c, state);
    // Inflation counter: optional trailing byte (1-127), absent when 0, so older saves and every other run are unchanged
    if (state->inflation > 0) cur_w8(c, (uint8_t)CLAMP(state->inflation, 1, 127));
}

bool save_serialize(const struct GameState *state, uint8_t *buffer, size_t buffer_size)
{
    if (buffer_size < save_serialized_size(state)) return false;

    SaveCursor body = { buffer + 8 + 4, buffer_size - 8 - 4 - 4, 0, false };
    write_payload(&body, state);

    if (body.overflow || body.pos != body.size) return false;

    // header: magic(8) + version(4), then payload, then checksum at the tail
    SaveCursor head = { buffer, buffer_size, 0, false };
    for (int i = 0; i < 8; i++) cur_w8(&head, (uint8_t)SAVE_MAGIC[i]);
    cur_w32(&head, SAVE_VERSION);

    uint32_t checksum = save_checksum(buffer + 8 + 4, body.pos);
    SaveCursor tail = { buffer, buffer_size, 8 + 4 + body.pos, false };
    cur_w32(&tail, checksum);

    return !head.overflow && !tail.overflow;
}

// ---------- deserialize ----------

static enum SaveResult g_last_result = SAVE_RESULT_NONE;

enum SaveResult save_last_result(void) { return g_last_result; }
void save_clear_last_result(void) { g_last_result = SAVE_RESULT_NONE; }

bool save_version_readable(uint32_t version)
{
    return version >= SAVE_VERSION_MIN && version <= SAVE_VERSION;
}

static bool read_live_round(SaveCursor *c, struct GameState *state)
{
    uint32_t v;
    uint8_t flag;
    if (!cur_rdbl(c, &state->score)) return false;
    #define READ_I32(target) do { if (!cur_r32(c, &v)) return false; (target) = (int)v; } while (0)
    READ_I32(state->current_hands);
    READ_I32(state->current_discards);
    READ_I32(state->hands_played_in_round);
    READ_I32(state->discards_used_in_round);
    for (int i = 0; i < GAME_POKER_HAND_COUNT; i++) READ_I32(state->poker_hands_played_this_round[i]);
    READ_I32(state->selected_cards_count);
    READ_I32(state->current_poker_hand);
    if (!cur_rdbl(c, &state->current_base_chips) || !cur_rdbl(c, &state->current_base_mult)) return false;
    if (!cur_r8(c, &flag)) return false;
    state->first_hand_drawn = flag != 0;
    if (!cur_r8(c, &flag) || flag > SORT_CRITERIA_SUIT) return false;
    state->sort_criteria = flag;

    struct BlindState *b = &state->blind_state;
    if (!cur_r8(c, &flag)) return false;
    b->disabled = (flag & 1) != 0;
    b->triggered = (flag & 2) != 0;
    b->prepped = (flag & 4) != 0;
    b->manacle_active = (flag & 8) != 0;
    if (!cur_r32(c, &b->eye_hands_played_mask)) return false;
    READ_I32(b->mouth_only_hand);
    READ_I32(b->ox_most_played_hand);
    READ_I32(b->discards_sub);
    READ_I32(b->hands_sub);
    if (!cur_rdbl(c, &b->chip_target_mult)) return false;
    #undef READ_I32

    if (state->current_hands < 0 || state->current_discards < 0 || state->hands_played_in_round < 0 ||
        state->discards_used_in_round < 0 || state->selected_cards_count < 0 || state->selected_cards_count > MAX_CARDS ||
        state->current_poker_hand < 0 || state->current_poker_hand >= GAME_POKER_HAND_COUNT) return false;
    for (int i = 0; i < GAME_POKER_HAND_COUNT; i++)
    {
        if (state->poker_hands_played_this_round[i] < 0) return false;
    }

    for (int i = 0; i < state->all_cards.card_count; i++)
    {
        if (!read_card_flags(c, &state->all_cards.cards[i])) return false;
    }
    for (int i = 0; i < state->jokers.joker_count; i++)
    {
        if (!cur_r8(c, &flag)) return false;
        state->jokers.jokers[i].debuffed = (flag & 1) != 0;
        state->jokers.jokers[i].face_down = (flag & 2) != 0;
    }
    state->played_hand.card_count = 0;
    state->scoring_card_count = 0;
    return read_index_list(c, state, &state->hand);
}

static bool read_live_shop(SaveCursor *c, struct GameState *state)
{
    uint32_t v;
    uint8_t flag, small;
    #define READ_I32(target) do { if (!cur_r32(c, &v)) return false; (target) = (int)v; } while (0)
    READ_I32(state->shop.rerolls);
    READ_I32(state->shop.item_count);
    READ_I32(state->shop.booster_count);
    READ_I32(state->shop.voucher_count);
    READ_I32(state->shop.total_boosters);
    READ_I32(state->shop.total_vouchers);
    #undef READ_I32
    if (state->shop.rerolls < 0 ||
        state->shop.item_count < 0 || state->shop.item_count > state->shop.total_items ||
        state->shop.total_boosters < 0 || state->shop.total_boosters > MAX_BOOSTERS ||
        state->shop.booster_count < 0 || state->shop.booster_count > state->shop.total_boosters ||
        state->shop.total_vouchers < 0 || state->shop.total_vouchers > MAX_SHOP_VOUCHERS ||
        state->shop.voucher_count < 0 || state->shop.voucher_count > state->shop.total_vouchers) return false;

    for (int i = 0; i < state->shop.total_items; i++)
    {
        if (!read_item(c, &state->shop.items[i])) return false;
    }
    for (int i = 0; i < state->shop.total_boosters; i++)
    {
        struct BoosterPack *p = &state->shop.boosters[i].booster;
        if (!cur_r8(c, &flag)) return false;
        state->shop.boosters[i].available = (flag & 1) != 0;
        state->shop.boosters[i].free_override = (flag & 2) != 0;
        if (!cur_r8(c, &small) || small >= BOOSTER_PACK_TYPE_COUNT) return false;
        p->type = small;
        if (!cur_r8(c, &small) || small >= BOOSTER_PACK_SIZE_COUNT) return false;
        p->size = small;
        if (!cur_r8(c, &small) || small >= BOOSTER_PACK_MAX_IMAGES) return false;
        p->image = small;
    }
    for (int i = 0; i < state->shop.total_vouchers; i++)
    {
        if (!cur_r8(c, &flag)) return false;
        state->shop.vouchers[i].available = (flag & 1) != 0;
        if (!cur_r32(c, &v)) return false;
        state->shop.vouchers[i].type = (int)v;
        if (state->shop.vouchers[i].type < -1 || state->shop.vouchers[i].type >= VOUCHER_TYPE_COUNT) return false;
    }
    return true;
}

static bool read_ext(SaveCursor *c, struct GameState *state)
{
    uint8_t live, count, flag;
    if (!cur_r8(c, &live) || live > 1) return false;
    if (!cur_r8(c, &count) || count > MAX_PENDING_TAG_PACKS) return false;
    for (int i = 0; i < count; i++)
    {
        uint8_t type, size;
        if (!cur_r8(c, &type) || !cur_r8(c, &size)) return false;
        if (type >= BOOSTER_PACK_TYPE_COUNT || size >= BOOSTER_PACK_SIZE_COUNT) return false;
        state->pending_tag_packs[i].type = type;
        state->pending_tag_packs[i].size = size;
    }
    state->pending_tag_pack_count = count;
    if (!cur_r8(c, &flag)) return false;
    state->shop_d6_active = (flag & 1) != 0;
    state->challenge = (int)(flag >> 1) - 1;
    if (state->challenge >= CHALLENGE_COUNT) return false;
    state->snapshot_live = live != 0;
    if (!live) return true;
    if (state->stage == GAME_STAGE_INGAME && state->sub_stage == GAME_SUBSTAGE_INGAME_PICK_HAND) return read_live_round(c, state);
    if (state->stage == GAME_STAGE_SHOP && state->sub_stage == GAME_SUBSTAGE_SHOP_MAIN) return read_live_shop(c, state);
    return false;
}

static bool deserialize_checked(struct GameState *state, const uint8_t *buffer, size_t buffer_size);

bool save_deserialize(struct GameState *state, const uint8_t *buffer, size_t buffer_size)
{
    g_last_result = SAVE_RESULT_CORRUPT;
    // the header is judged before the checksum: a future format may checksum differently, it is still not "corrupt"
    if (buffer_size >= 12 && memcmp(buffer, SAVE_MAGIC, 8) == 0)
    {
        uint32_t version = (uint32_t)buffer[8] | ((uint32_t)buffer[9] << 8) | ((uint32_t)buffer[10] << 16) | ((uint32_t)buffer[11] << 24);
        if (!save_version_readable(version))
        {
            g_last_result = SAVE_RESULT_UNKNOWN_VERSION;
            return false;
        }
    }
    bool ok = deserialize_checked(state, buffer, buffer_size);
    g_last_result = ok ? SAVE_RESULT_OK : SAVE_RESULT_CORRUPT;
    return ok;
}

static bool deserialize_checked(struct GameState *state, const uint8_t *buffer, size_t buffer_size)
{
    if (buffer_size < 8 + 4 + 4) return false;

    if (memcmp(buffer, SAVE_MAGIC, 8) != 0) return false;

    uint32_t version, stored_checksum;
    {
        // magic(8) + version(4) at the head
        SaveCursor head = { (uint8_t *)buffer, 12, 0, false };
        for (int i = 0; i < 8; i++)
        {
            uint8_t b;
            if (!cur_r8(&head, &b)) return false;
        }
        if (!cur_r32(&head, &version)) return false;

        // checksum(4) at the tail, after the payload
        size_t payload_size = buffer_size - 8 - 4 - 4;
        SaveCursor tail = { (uint8_t *)buffer, buffer_size, 8 + 4 + payload_size, false };
        if (!cur_r32(&tail, &stored_checksum)) return false;
    }
    if (!save_version_readable(version)) return false;

    size_t payload_size = buffer_size - 8 - 4 - 4;
    if (save_checksum(buffer + 8 + 4, payload_size) != stored_checksum) return false;

    SaveCursor body = { (uint8_t *)buffer + 8 + 4, payload_size, 0, false };
    SaveCursor *c = &body;

    char seed[16];
    if (!cur_rstr(c, seed, sizeof(seed))) return false;
    rng_set_seed(seed);

    uint64_t rng_states[RNG_STREAM_COUNT];
    for (int i = 0; i < RNG_STREAM_COUNT; i++)
    {
        if (!cur_r64(c, &rng_states[i])) return false;
    }
    rng_set_state(rng_states);

    uint32_t v;

    #define READ_U32(target) \
        do { if (!cur_r32(c, &v)) return false; (target) = (int)v; } while (0)

    READ_U32(state->ante);
    READ_U32(state->blind);
    READ_U32(state->round);
    READ_U32(state->total_hands);
    READ_U32(state->total_discards);
    READ_U32(state->wealth);
    READ_U32(state->joker_slots);
    READ_U32(state->consumable_slots);
    READ_U32(state->base_hand_size);
    READ_U32(state->ante_score_scaling);
    READ_U32(state->run_hand_size_modifier);
    READ_U32(state->ectoplasm_uses);
    READ_U32(state->double_tags);

    uint32_t joker_count, negative_count, item_count, card_count;
    if (!cur_r32(c, &joker_count)) return false;
    if (!cur_r32(c, &negative_count)) return false;
    if (!cur_r32(c, &item_count)) return false;
    if (!cur_r32(c, &card_count)) return false;

    if (joker_count > MAX_JOKERS || item_count > MAX_CONSUMABLES || card_count > MAX_CARDS) return false;
    state->jokers.joker_count = (uint16_t)joker_count;
    state->jokers.negative_count = (uint16_t)negative_count;
    state->consumables.item_count = (int)item_count;
    state->all_cards.card_count = (uint16_t)card_count;

    for (int i = 0; i < GAME_POKER_HAND_COUNT; i++)
    {
        READ_U32(state->poker_hand_base_chips[i]);
        READ_U32(state->poker_hand_base_mult[i]);
        READ_U32(state->poker_hand_level[i]);
    }

    for (int i = 0; i < state->jokers.joker_count; i++)
    {
        struct Joker *joker = &state->jokers.jokers[i];
        uint8_t type, edition;
        if (!cur_r8(c, &type)) return false;
        if (!cur_r8(c, &edition)) return false;
        if (type >= JOKER_TYPE_COUNT || edition >= CARD_EDITION_COUNT) return false;
        joker->type = type;
        joker->edition = edition;
        if (!cur_r32(c, &v)) return false;
        joker->param1 = (int)v;
        if (!cur_r32(c, &v)) return false;
        joker->param2 = (int)v;
        if (!cur_r32(c, &v)) return false;
        joker->value = (int)v;
        if (!cur_r32(c, &v)) return false;
        joker->sell_bonus = (int)v;
    }

    for (int i = 0; i < state->consumables.item_count; i++)
    {
        if (!cur_r32(c, &v)) return false;
        state->consumables.items[i].type = (enum ItemType)v;
        uint8_t type8;
        if (!cur_r8(c, &type8)) return false;
        state->consumables.items[i].planet.type = type8;
        if (!cur_r32(c, &v)) return false;
        state->consumables.items[i].planet.edition = (int)v;
        if (!cur_r32(c, &v)) return false;
        state->consumables.items[i].planet.sell_bonus = (int)v;
        if (!cur_r8(c, &type8)) return false;
        state->consumables.items[i].tarot.type = type8;
        if (!cur_r32(c, &v)) return false;
        state->consumables.items[i].tarot.edition = (int)v;
        if (!cur_r32(c, &v)) return false;
        state->consumables.items[i].tarot.sell_bonus = (int)v;
        if (!cur_r8(c, &type8)) return false;
        state->consumables.items[i].spectral.type = type8;
        if (!cur_r32(c, &v)) return false;
        state->consumables.items[i].spectral.edition = (int)v;
        if (!cur_r32(c, &v)) return false;
        state->consumables.items[i].spectral.sell_bonus = (int)v;

        // only the record of the item's own kind is used; the other two are filler
        const struct ConsumableItem *it = &state->consumables.items[i];
        bool valid = (it->type == ITEM_TYPE_PLANET && it->planet.type < PLANET_TYPE_COUNT && in_range(it->planet.edition, 0, CARD_EDITION_COUNT)) ||
                     (it->type == ITEM_TYPE_TAROT && it->tarot.type < TAROT_TYPE_COUNT && in_range(it->tarot.edition, 0, CARD_EDITION_COUNT)) ||
                     (it->type == ITEM_TYPE_SPECTRAL && it->spectral.type < SPECTRAL_TYPE_COUNT && in_range(it->spectral.edition, 0, CARD_EDITION_COUNT));
        if (!valid) return false;
    }

    for (int i = 0; i < state->all_cards.card_count; i++)
    {
        if (!read_card(c, &state->all_cards.cards[i]) || !card_fields_valid(&state->all_cards.cards[i])) return false;
    }

    uint32_t deck_count;
    if (!cur_r32(c, &deck_count)) return false;
    if (deck_count > MAX_CARDS) return false;
    state->full_deck.card_count = (uint16_t)deck_count;
    for (int i = 0; i < state->full_deck.card_count; i++)
    {
        if (!cur_r32(c, &v)) return false;
        state->full_deck.cards[i] = card_at(state, (int)v);
        if (state->full_deck.cards[i] == NULL) return false;
    }

    if (!cur_r32(c, &deck_count)) return false;
    if (deck_count > MAX_CARDS) return false;
    state->current_deck.card_count = (uint16_t)deck_count;
    for (int i = 0; i < state->current_deck.card_count; i++)
    {
        if (!cur_r32(c, &v)) return false;
        state->current_deck.cards[i] = card_at(state, (int)v);
        if (state->current_deck.cards[i] == NULL) return false;
    }

    READ_U32(state->last_used_consumable_item_type);
    READ_U32(state->last_used_consumable_tarot_planet_type);

    READ_U32(state->stats.cards_played);
    READ_U32(state->stats.cards_discarded);
    if (!cur_rdbl(c, &state->stats.max_score)) return false;
    READ_U32(state->stats.most_played_poker_hand);
    READ_U32(state->stats.cards_purchased);
    READ_U32(state->stats.times_rerolled);
    for (int i = 0; i < GAME_POKER_HAND_COUNT; i++)
    {
        READ_U32(state->stats.poker_hands_played[i]);
    }

    uint8_t flag;
    if (!cur_r8(c, &flag)) return false;
    state->flush_five_enabled = flag != 0;
    if (!cur_r8(c, &flag)) return false;
    state->flush_house_enabled = flag != 0;
    if (!cur_r8(c, &flag)) return false;
    state->five_of_a_kind_enabled = flag != 0;
    READ_U32(state->stage);
    READ_U32(state->sub_stage);
    memset(&state->blind_state, 0, sizeof(state->blind_state));
    state->blind_state.chip_target_mult = 1.0;
    for (int i = 0; i < GAME_BLIND_TYPE_COUNT; i++)
    {
        if (!cur_r8(c, &flag)) return false;
        state->blind_state.boss_used[i] = flag != 0;
    }

    for (int i = 0; i < state->jokers.joker_count; i++)
    {
        struct Joker *joker = &state->jokers.jokers[i];
        uint8_t tally;
        if (!cur_r8(c, &flag)) return false;
        if (!cur_r8(c, &tally)) return false;
        joker->eternal = (flag & 1) != 0;
        joker->perishable = (flag & 2) != 0;
        joker->rental = (flag & 4) != 0;
        joker->pinned = (flag & 8) != 0;
        joker->perish_tally = tally;
        joker->debuffed = joker->perishable && joker->perish_tally <= 0;
    }

    uint8_t small;
    if (!cur_r8(c, &small)) return false;
    state->selected_deck = small;
    if (!cur_r8(c, &small)) return false;
    state->selected_stake = small;
    if (!cur_r8(c, &flag)) return false;
    state->endless = flag != 0;
    if (!cur_r8(c, &flag)) return false;
    state->boss_rerolled_this_ante = flag != 0;
    if (state->selected_deck >= DECK_TYPE_COUNT || state->selected_stake >= STAKE_COUNT) return false;
    for (int i = 0; i < VOUCHER_TYPE_COUNT; i++)
    {
        if (!cur_r8(c, &flag)) return false;
        state->vouchers_owned[i] = flag != 0;
    }
    READ_U32(state->current_ante_voucher);
    READ_U32(state->skips);
    READ_U32(state->temp_hand_size_bonus);
    for (int i = 0; i < 2; i++)
    {
        READ_U32(state->blind_tags[i].type);
        READ_U32(state->blind_tags[i].orbital_hand);
    }
    uint32_t tag_count;
    if (!cur_r32(c, &tag_count)) return false;
    if (tag_count > MAX_ACTIVE_TAGS) return false;
    state->active_tag_count = (int)tag_count;
    for (int i = 0; i < state->active_tag_count; i++)
    {
        READ_U32(state->active_tags[i].type);
        READ_U32(state->active_tags[i].orbital_hand);
    }
    READ_U32(state->stats.hands_played_total);
    READ_U32(state->stats.unused_discards_total);
    READ_U32(state->shop.total_items);
    READ_U32(state->shop.reroll_cost);
    READ_U32(state->current_blinds[2].type);
    if (!cur_r8(c, &state->joker_pool_flags)) return false;
    if (state->shop.total_items < 0 || state->shop.total_items > MAX_ITEM_TYPES ||
        state->current_blinds[2].type < 0 || state->current_blinds[2].type >= GAME_BLIND_TYPE_COUNT) return false;
    if (state->blind < GAME_BLIND_SMALL || state->blind > 2 ||
        state->stage < GAME_STAGE_BLINDS || state->stage > GAME_STAGE_SHOP) return false;
    for (int i = 0; i < 2; i++)
    {
        if (!in_range(state->blind_tags[i].type, 0, TAG_TYPE_COUNT)) return false;
    }
    for (int i = 0; i < state->active_tag_count; i++)
    {
        if (!in_range(state->active_tags[i].type, 0, TAG_TYPE_COUNT)) return false;
    }
    // -1 = none (no voucher this ante / nothing used yet)
    if (!in_range(state->current_ante_voucher, -1, VOUCHER_TYPE_COUNT) ||
        !in_range(state->stats.most_played_poker_hand, 0, GAME_POKER_HAND_COUNT) ||
        !in_range(state->last_used_consumable_item_type, -1, ITEM_TYPE_SPECTRAL + 1) ||
        !in_range(state->last_used_consumable_tarot_planet_type, -1, TAROT_TYPE_COUNT)) return false;

    #undef READ_U32

    // The v6 payload ends here; v7 appends the extension block. A v6 file converts to "not live".
    state->snapshot_live = false;
    state->inflation = 0;
    state->pending_tag_pack_count = 0;
    state->shop_d6_active = false;
    state->challenge = -1;
    if (version >= 7 && !read_ext(c, state)) return false;
    if (version >= 7 && c->pos < c->size)
    {
        uint8_t infl;
        if (!cur_r8(c, &infl) || infl < 1 || infl > 127) return false;
        state->inflation = infl;
    }

    return !c->overflow && c->pos == c->size;
}

// ---------- file wrappers ----------

bool save_game_state_to_file(const struct GameState *state, const char *path)
{
    size_t size = save_serialized_size(state);
    uint8_t *buffer = malloc(size);
    if (buffer == NULL) return false;

    bool ok = save_serialize(state, buffer, size);

    if (ok)
    {
        FILE *f = fopen(path, "wb");
        if (f == NULL)
        {
            ok = false;
        }
        else
        {
            ok = fwrite(buffer, 1, size, f) == size;
            if (fclose(f) != 0) ok = false;
        }
    }

    free(buffer);
    return ok;
}

bool save_load_game_state_from_file(struct GameState *state, const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return false;

    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return false; }
    long size = ftell(f);
    if (size <= 0 || (unsigned long)size > 4UL * 1024UL * 1024UL) { fclose(f); return false; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return false; }

    uint8_t *buffer = malloc((size_t)size);
    if (buffer == NULL) { fclose(f); return false; }

    bool ok = fread(buffer, 1, (size_t)size, f) == (size_t)size;
    fclose(f);

    if (ok) ok = save_deserialize(state, buffer, (size_t)size);

    free(buffer);
    return ok;
}
