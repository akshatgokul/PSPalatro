#include "decks.h"

// core/decks.c — all 15 vanilla Balatro Decks.

#include <math.h>
#include "rng.h"
#include "vouchers.h"
#include "tags.h"

const struct DeckDef g_deck_defs[DECK_TYPE_COUNT] = {
    { DECK_RED,       "Red Deck",       0, 0, { "#2+1#- discard", "every round", NULL, NULL } },
    { DECK_BLUE,      "Blue Deck",      0, 2, { "#3+1#- hand", "every round", NULL, NULL } },
    { DECK_YELLOW,    "Yellow Deck",    1, 2, { "Start with", "extra #4$10#-", NULL, NULL } },
    { DECK_GREEN,     "Green Deck",     2, 2, { "At end of each Round:", "#4$2#- per remaining Hand", "#4$1#- per remaining Discard", "Earn no Interest" } },
    { DECK_BLACK,     "Black Deck",     3, 2, { "#5+1#- Joker slot", "#3-1#- hand", "every round", NULL } },
    { DECK_MAGIC,     "Magic Deck",     0, 3, { "Start run with the", "#dCrystal Ball#- voucher", "and #52#- copies of", "#dThe Fool#-" } },
    { DECK_NEBULA,    "Nebula Deck",    3, 0, { "Start run with the", "#dTelescope#- voucher", "#2-1#- consumable slot", NULL } },
    { DECK_GHOST,     "Ghost Deck",     6, 2, { "#3Spectral#- cards may", "appear in the shop,", "start with a #3Hex#- card", NULL } },
    { DECK_ABANDONED, "Abandoned Deck", 3, 3, { "Start run with", "no #5Face Cards#-", "in your deck", NULL } },
    { DECK_CHECKERED, "Checkered Deck", 1, 3, { "Start run with", "#526#- Spades and", "#526#- Hearts in deck", NULL } },
    { DECK_ZODIAC,    "Zodiac Deck",    3, 4, { "Start run with", "#dTarot Merchant#-,", "#3Planet Merchant#-,", "and #5Overstock#-" } },
    { DECK_PAINTED,   "Painted Deck",   4, 3, { "#5+2#- hand size,", "#2-1#- Joker slot", NULL, NULL } },
    { DECK_ANAGLYPH,  "Anaglyph Deck",  2, 4, { "After defeating each", "#5Boss Blind#-, gain a", "#5Double Tag#-", NULL } },
    { DECK_PLASMA,    "Plasma Deck",    4, 2, { "Balance #3Chips#- and", "#2Mult#- when calculating", "score for played hand", "#5X2#- base Blind size" } },
    { DECK_ERRATIC,   "Erratic Deck",   2, 3, { "All #5Ranks#- and", "#5Suits#- in deck", "are randomized", NULL } },
};

static void deck_add_tarot_consumable(struct GameState *state, int tarot_type)
{
    if (state->consumables.item_count >= MAX_CONSUMABLES) return;
    struct ConsumableItem *item = &state->consumables.items[state->consumables.item_count++];
    memset(item, 0, sizeof(*item));
    item->type = ITEM_TYPE_TAROT;
    item->tarot.type = (uint8_t)tarot_type;
    item->tarot.edition = CARD_EDITION_BASE;
    item->tarot.sell_bonus = 0;
    item->tarot.draw.alpha = 1.0f;
    item->tarot.draw.scale = 1.0f;
}

static void deck_add_spectral_consumable(struct GameState *state, int spectral_type)
{
    if (state->consumables.item_count >= MAX_CONSUMABLES) return;
    struct ConsumableItem *item = &state->consumables.items[state->consumables.item_count++];
    memset(item, 0, sizeof(*item));
    item->type = ITEM_TYPE_SPECTRAL;
    item->spectral.type = (uint8_t)spectral_type;
    item->spectral.edition = CARD_EDITION_BASE;
    item->spectral.sell_bonus = 0;
    item->spectral.draw.alpha = 1.0f;
    item->spectral.draw.scale = 1.0f;
}

int deck_starting_size(int deck_type)
{
    return deck_type == DECK_ABANDONED ? 40 : 52;
}

void deck_build_full_deck(struct GameState *state)
{
    int card_count = 0;
    int deck = state->selected_deck;

    if (deck == DECK_ERRATIC)
    {
        for (int i = 0; i < 52; i++)
        {
            struct Card *c = &state->all_cards.cards[card_count];
            memset(c, 0, sizeof(*c));
            c->rank = (uint8_t)rng_range(RNG_STREAM_DECK, 0, CARD_RANK_COUNT - 1);
            c->suit = (uint8_t)rng_range(RNG_STREAM_DECK, 0, 3);
            c->enhancement = CARD_ENHANCEMENT_NONE;
            c->edition = CARD_EDITION_BASE;
            c->seal = CARD_SEAL_NONE;
            c->draw.alpha = 1.0f;
            c->draw.scale = 1.0f;
            state->full_deck.cards[card_count] = c;
            card_count++;
        }
    }
    else
    {
        for (int suit = 0; suit < 4; suit++)
        {
            int effective_suit = suit;
            if (deck == DECK_CHECKERED)
            {
                if (suit == CARD_SUIT_CLUBS) effective_suit = CARD_SUIT_SPADES;
                else if (suit == CARD_SUIT_DIAMONDS) effective_suit = CARD_SUIT_HEARTS;
            }

            for (int rank = 0; rank < CARD_RANK_COUNT; rank++)
            {
                if (deck == DECK_ABANDONED &&
                    (rank == CARD_RANK_JACK || rank == CARD_RANK_QUEEN || rank == CARD_RANK_KING))
                {
                    continue;
                }

                struct Card *c = &state->all_cards.cards[card_count];
                memset(c, 0, sizeof(*c));
                c->rank = (uint8_t)rank;
                c->suit = (uint8_t)effective_suit;
                c->enhancement = CARD_ENHANCEMENT_NONE;
                c->edition = CARD_EDITION_BASE;
                c->seal = CARD_SEAL_NONE;
                c->draw.alpha = 1.0f;
                c->draw.scale = 1.0f;
                state->full_deck.cards[card_count] = c;
                card_count++;
            }
        }
    }

    state->all_cards.card_count = (uint16_t)card_count;
    state->full_deck.card_count = (uint16_t)card_count;
}

static const struct ChallengeDef *s_active_challenge;

const struct ChallengeDef *challenge_active(void) { return s_active_challenge; }

void challenge_activate(int challenge)
{
    s_active_challenge = (challenge >= 0 && challenge < CHALLENGE_COUNT) ? &g_challenges[challenge] : NULL;
}

// Challenge starting values (Lua order: modifiers, then vouchers, then consumables). Jokers are added by game.c.
static void challenge_apply_to_run(struct GameState *state, const struct ChallengeDef *ch)
{
    state->wealth = challenge_dollars(ch, state->wealth);
    state->total_hands = challenge_hands(ch, state->total_hands);
    state->total_discards = challenge_discards(ch, state->total_discards);
    state->base_hand_size = challenge_hand_size(ch, state->base_hand_size);
    state->joker_slots = challenge_joker_slots(ch, state->joker_slots);
    state->consumable_slots = challenge_consumable_slots(ch, state->consumable_slots);
    state->shop.reroll_cost = challenge_reroll_cost(ch, state->shop.reroll_cost);
    for (int i = 0; i < ch->voucher_count; i++) voucher_redeem(state, ch->vouchers[i]);
    for (int i = 0; i < ch->consumable_count; i++)
    {
        if (ch->consumables[i].kind == CH_CONS_TAROT) deck_add_tarot_consumable(state, ch->consumables[i].type);
        else deck_add_spectral_consumable(state, ch->consumables[i].type);
    }
}

void deck_apply_to_run(struct GameState *state)
{
    // A challenge replaces the deck bonuses ("Challenge Deck" has none)
    if (challenge_active() != NULL) challenge_apply_to_run(state, challenge_active());
    else
    switch (state->selected_deck)
    {
        case DECK_RED:
            state->total_discards += 1;
            break;

        case DECK_BLUE:
            state->total_hands += 1;
            break;

        case DECK_YELLOW:
            state->wealth += 10;
            break;

        case DECK_GREEN:
            // Handled passively via deck_has_interest / deck_money_per_hand / deck_money_per_discard
            break;

        case DECK_BLACK:
            state->joker_slots += 1;
            state->total_hands = MAX(1, state->total_hands - 1);
            break;

        case DECK_MAGIC:
            voucher_redeem(state, VOUCHER_CRYSTAL_BALL);
            deck_add_tarot_consumable(state, TAROT_TYPE_FOOL);
            deck_add_tarot_consumable(state, TAROT_TYPE_FOOL);
            break;

        case DECK_NEBULA:
            voucher_redeem(state, VOUCHER_TELESCOPE);
            state->consumable_slots = MAX(0, state->consumable_slots - 1);
            break;

        case DECK_GHOST:
            deck_add_spectral_consumable(state, SPECTRAL_TYPE_HEX);
            break;

        case DECK_ZODIAC:
            voucher_redeem(state, VOUCHER_TAROT_MERCHANT);
            voucher_redeem(state, VOUCHER_PLANET_MERCHANT);
            voucher_redeem(state, VOUCHER_OVERSTOCK);
            break;

        case DECK_PAINTED:
            state->base_hand_size += 2;
            state->joker_slots = MAX(1, state->joker_slots - 1);
            break;

        case DECK_ABANDONED:
        case DECK_CHECKERED:
        case DECK_ANAGLYPH:
        case DECK_PLASMA:
        case DECK_ERRATIC:
        default:
            break;
    }

    // If a starting deck voucher collided with the pre-rolled Ante 1 voucher, re-roll it
    if (state->current_ante_voucher < 0 || !voucher_can_appear(state, state->current_ante_voucher))
    {
        state->current_ante_voucher = voucher_pick_next(state, NULL, 0);
    }
}

bool deck_plasma_balance(const struct GameState *state, double *chips, double *mult)
{
    if (state->selected_deck != DECK_PLASMA) return false;
    double tot = (*chips) + (*mult);
    double balanced = floor(tot / 2.0);
    *chips = balanced;
    *mult = balanced;
    return true;
}

double deck_ante_scaling(const struct GameState *state)
{
    return (state->selected_deck == DECK_PLASMA) ? 2.0 : 1.0;
}

bool deck_on_boss_defeat(struct GameState *state)
{
    // Typecast: beating this ante's Boss makes every joker Eternal and/or closes the joker slots
    if (challenge_boss_makes_jokers_eternal(challenge_active(), state->ante))
        for (int i = 0; i < state->jokers.joker_count; i++) state->jokers.jokers[i].eternal = true;
    if (challenge_boss_zeroes_joker_slots(challenge_active(), state->ante)) state->joker_slots = 0;
    if (state->selected_deck != DECK_ANAGLYPH) return false;
    tag_add(state, TAG_DOUBLE, GAME_POKER_HAND_NONE);
    return true;
}

bool deck_has_interest(const struct GameState *state)
{
    return challenge_interest_enabled(challenge_active(), state->selected_deck != DECK_GREEN);
}

int deck_money_per_hand(const struct GameState *state)
{
    return challenge_money_per_hand(challenge_active(), (state->selected_deck == DECK_GREEN) ? 2 : 1);
}

int deck_money_per_discard(const struct GameState *state)
{
    return (state->selected_deck == DECK_GREEN) ? 1 : 0;
}

double deck_spectral_rate(const struct GameState *state)
{
    return (state->selected_deck == DECK_GHOST) ? 2.0 : 0.0;
}
