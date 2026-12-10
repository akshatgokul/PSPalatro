#include "save.h"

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

static void cur_w8(SaveCursor *c, uint8_t v)
{
    if (c->pos + 1 > c->size) { c->overflow = true; return; }
    c->buf[c->pos++] = v;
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

static uint32_t fnv1a(const uint8_t *data, size_t len)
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

size_t save_serialized_size(const struct GameState *state)
{
    size_t sz = 0;
    sz += 8;                                        // magic
    sz += 4;                                       // version
    sz += 4;                                       // checksum
    sz += 16;                                      // seed string (len byte + 15 chars)
    sz += 8 * RNG_STREAM_COUNT;                     // rng stream states
    sz += 4 * 14;                                  // 10 run scalars + joker/negative/item/card counts
    sz += 4 * GAME_POKER_HAND_COUNT * 3;           // hand base chips/mult + levels
    sz += (size_t)state->jokers.joker_count * (1 + 1 + 4 + 4 + 4);   // type, edition, param1, value, sell_bonus
    sz += (size_t)state->consumables.item_count * (4 + 1 + 4 + 1 + 4); // item type + planet/tarot pairs
    sz += (size_t)state->all_cards.card_count * 8;   // cards
    sz += 4 + (size_t)state->full_deck.card_count * 4;   // full deck indexes
    sz += 4 + (size_t)state->current_deck.card_count * 4;// current deck indexes
    sz += 4 * 2;                                   // last used consumable
    sz += 28;                                      // stats scalars (incl. double max_score)
    sz += 4 * GAME_POKER_HAND_COUNT;                // stats poker hands played
    sz += 11;                                      // flush flags (3) + stage/sub_stage (8)
    return sz;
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
    uint8_t selected;
    if (!cur_r8(c, &selected)) return false;
    card->selected = selected != 0;
    return true;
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

bool save_serialize(const struct GameState *state, uint8_t *buffer, size_t buffer_size)
{
    if (buffer_size < save_serialized_size(state)) return false;

    uint64_t rng_states[RNG_STREAM_COUNT];
    rng_get_state(rng_states);

    SaveCursor body = { buffer + 8 + 4, buffer_size - 8 - 4 - 4, 0, false };
    SaveCursor *c = &body;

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
        cur_w32(c, (uint32_t)joker->value);
        cur_w32(c, (uint32_t)joker->sell_bonus);
    }

    for (int i = 0; i < state->consumables.item_count && i < MAX_CONSUMABLES; i++)
    {
        cur_w32(c, (uint32_t)state->consumables.items[i].type);
        cur_w8(c, state->consumables.items[i].planet.type);
        cur_w32(c, (uint32_t)state->consumables.items[i].planet.edition);
        cur_w8(c, state->consumables.items[i].tarot.type);
        cur_w32(c, (uint32_t)state->consumables.items[i].tarot.edition);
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

    if (body.overflow || body.pos != body.size) return false;

    // header: magic(8) + version(4), then payload, then checksum at the tail
    SaveCursor head = { buffer, buffer_size, 0, false };
    for (int i = 0; i < 8; i++) cur_w8(&head, (uint8_t)SAVE_MAGIC[i]);
    cur_w32(&head, SAVE_VERSION);

    uint32_t checksum = fnv1a(buffer + 8 + 4, body.pos);
    SaveCursor tail = { buffer, buffer_size, 8 + 4 + body.pos, false };
    cur_w32(&tail, checksum);

    return !head.overflow && !tail.overflow;
}

// ---------- deserialize ----------

bool save_deserialize(struct GameState *state, const uint8_t *buffer, size_t buffer_size)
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
    if (version != SAVE_VERSION) return false;

    size_t payload_size = buffer_size - 8 - 4 - 4;
    if (fnv1a(buffer + 8 + 4, payload_size) != stored_checksum) return false;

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
        joker->type = type;
        joker->edition = edition;
        if (!cur_r32(c, &v)) return false;
        joker->param1 = (int)v;
        if (!cur_r32(c, &v)) return false;
        joker->value = (int)v;
        if (!cur_r32(c, &v)) return false;
        joker->sell_bonus = (int)v;
        joker->repeat = 0;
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
        if (!cur_r8(c, &type8)) return false;
        state->consumables.items[i].tarot.type = type8;
        if (!cur_r32(c, &v)) return false;
        state->consumables.items[i].tarot.edition = (int)v;
    }

    for (int i = 0; i < state->all_cards.card_count; i++)
    {
        if (!read_card(c, &state->all_cards.cards[i])) return false;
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

    #undef READ_U32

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
