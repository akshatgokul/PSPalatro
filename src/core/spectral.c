#include "spectral.h"
#include "rng.h"
#include "decks.h"

// core/spectral.c — vanilla Spectral effects (card.lua use_consumeable).

#define SPECTRAL_STREAM RNG_STREAM_EVENT

static const uint8_t g_spectral_card_enhancements[] = {
    // P_CENTER_POOLS.Enhanced minus m_stone
    CARD_ENHANCEMENT_BONUS, CARD_ENHANCEMENT_MULT, CARD_ENHANCEMENT_WILD, CARD_ENHANCEMENT_GLASS,
    CARD_ENHANCEMENT_STEEL, CARD_ENHANCEMENT_GOLD, CARD_ENHANCEMENT_LUCKY
};

static void refs_remove(struct CardReferences *refs, struct Card *card)
{
    for (int i = 0; i < refs->card_count; i++)
    {
        if (refs->cards[i] != card) continue;
        for (int j = i + 1; j < refs->card_count; j++) refs->cards[j - 1] = refs->cards[j];
        refs->card_count--;
        return;
    }
}

static void destroy_hand_card(struct GameState *gs, struct Card *card, struct SpectralResult *res)
{
    if (card->selected) gs->selected_cards_count--;
    refs_remove(&gs->hand, card);
    refs_remove(&gs->full_deck, card);
    res->destroyed[res->destroyed_count++] = card;
}

// New playing card in hand + full deck (vanilla create_playing_card / Cryptid copy)
static struct Card *add_hand_card(struct GameState *gs, const struct Card *proto, struct SpectralResult *res)
{
    if (gs->all_cards.card_count >= MAX_CARDS || res->created_count >= SPECTRAL_MAX_CREATED) return NULL;

    struct Card *card = &gs->all_cards.cards[gs->all_cards.card_count++];
    *card = *proto;
    card->selected = false;
    gs->full_deck.cards[gs->full_deck.card_count++] = card;
    gs->hand.cards[gs->hand.card_count++] = card;
    res->created[res->created_count++] = card;
    return card;
}

static struct Card *first_selected(const struct GameState *gs)
{
    for (int i = 0; i < gs->hand.card_count; i++)
    {
        if (gs->hand.cards[i]->selected) return gs->hand.cards[i];
    }
    return NULL;
}

static void unselect_all(struct GameState *gs)
{
    for (int i = 0; i < gs->hand.card_count; i++) gs->hand.cards[i]->selected = false;
    gs->selected_cards_count = 0;
}

static bool has_joker_room(const struct GameState *gs)
{
    // Negative jokers do not occupy slots
    return (gs->jokers.joker_count - gs->jokers.negative_count) < gs->joker_slots;
}

static int random_editionless_joker(const struct GameState *gs)
{
    int pool[MAX_JOKERS];
    int count = 0;
    for (int i = 0; i < gs->jokers.joker_count; i++)
    {
        if (gs->jokers.jokers[i].edition == CARD_EDITION_BASE) pool[count++] = i;
    }
    if (count == 0) return -1;
    return pool[rng_range(SPECTRAL_STREAM, 0, count - 1)];
}

// Destroy every non-Eternal joker except `keep` (Ankh/Hex).
static void keep_only_joker(struct GameState *gs, int keep)
{
    int dst = 0;
    int neg = 0;
    for (int i = 0; i < gs->jokers.joker_count; i++)
    {
        if (i == keep || gs->jokers.jokers[i].eternal)
        {
            if (dst != i) gs->jokers.jokers[dst] = gs->jokers.jokers[i];
            if (gs->jokers.jokers[dst].edition == CARD_EDITION_NEGATIVE) neg++;
            dst++;
        }
    }
    gs->jokers.joker_count = (uint16_t)dst;
    gs->jokers.negative_count = (uint16_t)neg;
}

bool spectral_can_use(const struct GameState *gs, int type, bool hand_active)
{
    switch (type)
    {
        case SPECTRAL_TYPE_BLACK_HOLE:
            return true;
        case SPECTRAL_TYPE_WRAITH:
        case SPECTRAL_TYPE_SOUL:
            return has_joker_room(gs);
        case SPECTRAL_TYPE_ANKH:
            // needs a joker, a limit > 1 and room for the copy (check_use)
            return gs->jokers.joker_count > 0 && gs->joker_slots > 1 && has_joker_room(gs);
        case SPECTRAL_TYPE_ECTOPLASM:
        case SPECTRAL_TYPE_HEX:
            for (int i = 0; i < gs->jokers.joker_count; i++)
            {
                if (gs->jokers.jokers[i].edition == CARD_EDITION_BASE) return true;
            }
            return false;
        case SPECTRAL_TYPE_FAMILIAR:
        case SPECTRAL_TYPE_GRIM:
        case SPECTRAL_TYPE_INCANTATION:
        case SPECTRAL_TYPE_IMMOLATE:
        case SPECTRAL_TYPE_SIGIL:
        case SPECTRAL_TYPE_OUIJA:
            return hand_active && gs->hand.card_count > 1;
        case SPECTRAL_TYPE_AURA:
        {
            if (!hand_active || gs->selected_cards_count != 1) return false;
            const struct Card *card = first_selected(gs);
            return card != NULL && card->edition == CARD_EDITION_BASE;
        }
        case SPECTRAL_TYPE_TALISMAN:
        case SPECTRAL_TYPE_DEJA_VU:
        case SPECTRAL_TYPE_TRANCE:
        case SPECTRAL_TYPE_MEDIUM:
        case SPECTRAL_TYPE_CRYPTID:
            return hand_active && gs->selected_cards_count == 1 && first_selected(gs) != NULL;
    }
    return false;
}

static void use_destroy_and_create(struct GameState *gs, int type, struct SpectralResult *res)
{
    struct Card *victim = gs->hand.cards[rng_range(SPECTRAL_STREAM, 0, gs->hand.card_count - 1)];
    destroy_hand_card(gs, victim, res);

    int count = type == SPECTRAL_TYPE_FAMILIAR ? 3 : (type == SPECTRAL_TYPE_GRIM ? 2 : 4);
    for (int i = 0; i < count; i++)
    {
        struct Card proto;
        memset(&proto, 0, sizeof(proto));
        if (type == SPECTRAL_TYPE_FAMILIAR) proto.rank = (uint8_t)rng_range(SPECTRAL_STREAM, CARD_RANK_JACK, CARD_RANK_KING);
        else if (type == SPECTRAL_TYPE_GRIM) proto.rank = CARD_RANK_ACE;
        else proto.rank = (uint8_t)rng_range(SPECTRAL_STREAM, CARD_RANK_2, CARD_RANK_10);
        proto.suit = (uint8_t)rng_range(SPECTRAL_STREAM, 0, 3);
        proto.enhancement = g_spectral_card_enhancements[rng_range(SPECTRAL_STREAM, 0, (int)sizeof(g_spectral_card_enhancements) - 1)];
        add_hand_card(gs, &proto, res);
    }
}

void spectral_use(struct GameState *gs, int type, struct SpectralResult *res)
{
    memset(res, 0, sizeof(*res));
    res->create_joker_rarity = -1;

    switch (type)
    {
        case SPECTRAL_TYPE_FAMILIAR:
        case SPECTRAL_TYPE_GRIM:
        case SPECTRAL_TYPE_INCANTATION:
            use_destroy_and_create(gs, type, res);
            break;
        case SPECTRAL_TYPE_TALISMAN:
        case SPECTRAL_TYPE_DEJA_VU:
        case SPECTRAL_TYPE_TRANCE:
        case SPECTRAL_TYPE_MEDIUM:
        {
            static const uint8_t seals[] = { CARD_SEAL_GOLD, CARD_SEAL_RED, CARD_SEAL_BLUE, CARD_SEAL_PURPLE };
            int seal = type == SPECTRAL_TYPE_TALISMAN ? 0 : type == SPECTRAL_TYPE_DEJA_VU ? 1 : type == SPECTRAL_TYPE_TRANCE ? 2 : 3;
            first_selected(gs)->seal = seals[seal];
            unselect_all(gs);
            break;
        }
        case SPECTRAL_TYPE_AURA:
            first_selected(gs)->edition = (uint8_t)spectral_poll_guaranteed_edition(SPECTRAL_STREAM);
            unselect_all(gs);
            break;
        case SPECTRAL_TYPE_WRAITH:
            res->create_joker_rarity = JOKER_RARITY_RARE;
            gs->wealth = 0;
            break;
        case SPECTRAL_TYPE_SOUL:
            res->create_joker_rarity = JOKER_RARITY_LEGENDARY;
            break;
        case SPECTRAL_TYPE_SIGIL:
        {
            int suit = rng_range(SPECTRAL_STREAM, 0, 3);
            for (int i = 0; i < gs->hand.card_count; i++) gs->hand.cards[i]->suit = (uint8_t)suit;
            break;
        }
        case SPECTRAL_TYPE_OUIJA:
        {
            int rank = rng_range(SPECTRAL_STREAM, CARD_RANK_2, CARD_RANK_ACE);
            for (int i = 0; i < gs->hand.card_count; i++) gs->hand.cards[i]->rank = (uint8_t)rank;
            gs->run_hand_size_modifier -= 1;
            break;
        }
        case SPECTRAL_TYPE_ECTOPLASM:
        {
            int index = random_editionless_joker(gs);
            gs->jokers.jokers[index].edition = CARD_EDITION_NEGATIVE;
            gs->jokers.negative_count++;
            // vanilla ecto_minus: the n-th Ectoplasm removes n hand size
            gs->ectoplasm_uses++;
            gs->run_hand_size_modifier -= gs->ectoplasm_uses;
            break;
        }
        case SPECTRAL_TYPE_IMMOLATE:
        {
            struct Card *pool[MAX_CARDS];
            int count = gs->hand.card_count;
            for (int i = 0; i < count; i++) pool[i] = gs->hand.cards[i];
            int destroy = MIN(SPECTRAL_MAX_DESTROYED, count);
            for (int i = 0; i < destroy; i++)
            {
                int j = rng_range(SPECTRAL_STREAM, i, count - 1);
                struct Card *tmp = pool[i]; pool[i] = pool[j]; pool[j] = tmp;
                destroy_hand_card(gs, pool[i], res);
            }
            gs->wealth += 20;
            break;
        }
        case SPECTRAL_TYPE_ANKH:
        {
            int chosen = rng_range(SPECTRAL_STREAM, 0, gs->jokers.joker_count - 1);
            struct Joker copy = gs->jokers.jokers[chosen];
            keep_only_joker(gs, chosen);
            // the copy never keeps Negative
            if (copy.edition == CARD_EDITION_NEGATIVE) copy.edition = CARD_EDITION_BASE;
            if (gs->jokers.joker_count < MAX_JOKERS)
            {
                gs->jokers.jokers[gs->jokers.joker_count++] = copy;
            }
            break;
        }
        case SPECTRAL_TYPE_HEX:
        {
            int index = random_editionless_joker(gs);
            gs->jokers.jokers[index].edition = CARD_EDITION_POLYCHROME;
            keep_only_joker(gs, index);
            break;
        }
        case SPECTRAL_TYPE_CRYPTID:
        {
            struct Card *source = first_selected(gs);
            unselect_all(gs);
            add_hand_card(gs, source, res);
            add_hand_card(gs, source, res);
            break;
        }
        case SPECTRAL_TYPE_BLACK_HOLE:
            res->level_up_all_hands = true;
            break;
    }
}

int spectral_poll_guaranteed_edition(int stream)
{
    double poll = rng_double(stream, 0.0, 1.0);
    if (poll > 1.0 - 0.006 * 25) return CARD_EDITION_POLYCHROME;
    if (poll > 1.0 - 0.02 * 25) return CARD_EDITION_HOLOGRAPHIC;
    return CARD_EDITION_FOIL;
}

int spectral_roll_hidden(bool soul_allowed, bool black_hole_allowed)
{
    int type = -1;
    const struct ChallengeDef *ch = challenge_active();
    if (challenge_is_banned(ch, CH_BAN_SPECTRAL, SPECTRAL_TYPE_SOUL)) soul_allowed = false;
    if (challenge_is_banned(ch, CH_BAN_SPECTRAL, SPECTRAL_TYPE_BLACK_HOLE)) black_hole_allowed = false;
    if (soul_allowed && rng_chance(RNG_STREAM_BOOSTER, 3, 1000)) type = SPECTRAL_TYPE_SOUL;
    if (black_hole_allowed && rng_chance(RNG_STREAM_BOOSTER, 3, 1000)) type = SPECTRAL_TYPE_BLACK_HOLE;
    return type;
}

int spectral_pick_pack_type(const int excluded[], int excluded_count)
{
    int hidden = spectral_roll_hidden(true, true);
    if (hidden >= 0) return hidden;
    return spectral_pick_type(excluded, excluded_count);
}

int spectral_pick_type(const int excluded[], int excluded_count)
{
    int pool[SPECTRAL_TYPE_POOL_COUNT];
    int count = 0;
    for (int type = 0; type < SPECTRAL_TYPE_POOL_COUNT; type++)
    {
        bool skip = challenge_is_banned(challenge_active(), CH_BAN_SPECTRAL, type);
        for (int j = 0; j < excluded_count; j++) skip = skip || excluded[j] == type;
        if (!skip) pool[count++] = type;
    }

    if (count == 0) return rng_range(RNG_STREAM_BOOSTER, 0, SPECTRAL_TYPE_POOL_COUNT - 1);
    return pool[rng_range(RNG_STREAM_BOOSTER, 0, count - 1)];
}
