// tests/test_spectrals.c — all 18 Spectral cards on a controlled deck
// (vanilla card.lua use_consumeable / can_use_consumeable).

#include "tests.h"
#include "../src/core/spectral.h"
#include "../src/core/rng.h"

static struct GameState gs;

// 8-card hand (2..9 of hearts), also the full deck; 5 joker slots
static void setup(int joker_count)
{
    memset(&gs, 0, sizeof(gs));
    rng_set_seed("SPECTRAL");
    for (int i = 0; i < 8; i++)
    {
        struct Card *c = &gs.all_cards.cards[gs.all_cards.card_count++];
        c->rank = (uint8_t)(CARD_RANK_2 + i);
        c->suit = (uint8_t)(i % 4);
        gs.full_deck.cards[gs.full_deck.card_count++] = c;
        gs.hand.cards[gs.hand.card_count++] = c;
    }
    gs.joker_slots = 5;
    gs.wealth = 10;
    for (int i = 0; i < joker_count; i++)
    {
        gs.jokers.jokers[i].type = (uint8_t)(JOKER_TYPE_JOKER + i);
        gs.jokers.jokers[i].param1 = 100 + i;
    }
    gs.jokers.joker_count = (uint16_t)joker_count;
}

static void select_card(int index)
{
    gs.hand.cards[index]->selected = true;
    gs.selected_cards_count++;
}

static bool in_refs(const struct CardReferences *refs, const struct Card *card)
{
    for (int i = 0; i < refs->card_count; i++) if (refs->cards[i] == card) return true;
    return false;
}

static void test_destroy_and_create(int type, int created, int rank_min, int rank_max)
{
    struct SpectralResult res;
    setup(0);
    TEST_ASSERT(spectral_can_use(&gs, type, true));
    TEST_ASSERT(!spectral_can_use(&gs, type, false));
    spectral_use(&gs, type, &res);
    TEST_ASSERT_EQ_INT(res.destroyed_count, 1);
    TEST_ASSERT_EQ_INT(res.created_count, created);
    TEST_ASSERT_EQ_INT(gs.hand.card_count, 8 - 1 + created);
    TEST_ASSERT_EQ_INT(gs.full_deck.card_count, 8 - 1 + created);
    TEST_ASSERT(!in_refs(&gs.hand, res.destroyed[0]));
    TEST_ASSERT(!in_refs(&gs.full_deck, res.destroyed[0]));
    for (int i = 0; i < res.created_count; i++)
    {
        const struct Card *c = res.created[i];
        TEST_ASSERT(c->rank >= rank_min && c->rank <= rank_max);
        // random Enhanced (never Stone, never plain)
        TEST_ASSERT(c->enhancement != CARD_ENHANCEMENT_NONE && c->enhancement != CARD_ENHANCEMENT_STONE);
        TEST_ASSERT(in_refs(&gs.hand, c) && in_refs(&gs.full_deck, c));
    }

    // needs more than one card in hand
    setup(0);
    gs.hand.card_count = 1;
    TEST_ASSERT(!spectral_can_use(&gs, type, true));
}

static void test_seal(int type, int seal)
{
    struct SpectralResult res;
    setup(0);
    TEST_ASSERT(!spectral_can_use(&gs, type, true));    // nothing selected
    select_card(3);
    TEST_ASSERT(spectral_can_use(&gs, type, true));
    spectral_use(&gs, type, &res);
    TEST_ASSERT_EQ_INT(gs.hand.cards[3]->seal, seal);
    TEST_ASSERT_EQ_INT(gs.hand.cards[2]->seal, CARD_SEAL_NONE);
    TEST_ASSERT_EQ_INT(gs.selected_cards_count, 0);
    TEST_ASSERT(!gs.hand.cards[3]->selected);
    select_card(1);
    select_card(2);
    TEST_ASSERT(!spectral_can_use(&gs, type, true));    // max 1 selected
}

int test_spectrals(void)
{
    g_test_failures = 0;
    struct SpectralResult res;

    // Familiar: 3 Enhanced face cards; Grim: 2 Enhanced Aces; Incantation: 4 Enhanced 2-10
    test_destroy_and_create(SPECTRAL_TYPE_FAMILIAR, 3, CARD_RANK_JACK, CARD_RANK_KING);
    test_destroy_and_create(SPECTRAL_TYPE_GRIM, 2, CARD_RANK_ACE, CARD_RANK_ACE);
    test_destroy_and_create(SPECTRAL_TYPE_INCANTATION, 4, CARD_RANK_2, CARD_RANK_10);

    test_seal(SPECTRAL_TYPE_TALISMAN, CARD_SEAL_GOLD);
    test_seal(SPECTRAL_TYPE_DEJA_VU, CARD_SEAL_RED);
    test_seal(SPECTRAL_TYPE_TRANCE, CARD_SEAL_BLUE);
    test_seal(SPECTRAL_TYPE_MEDIUM, CARD_SEAL_PURPLE);

    // Aura: Foil/Holo/Poly on 1 selected editionless card
    setup(0);
    select_card(0);
    TEST_ASSERT(spectral_can_use(&gs, SPECTRAL_TYPE_AURA, true));
    spectral_use(&gs, SPECTRAL_TYPE_AURA, &res);
    TEST_ASSERT(gs.hand.cards[0]->edition >= CARD_EDITION_FOIL && gs.hand.cards[0]->edition <= CARD_EDITION_POLYCHROME);
    select_card(0);
    TEST_ASSERT(!spectral_can_use(&gs, SPECTRAL_TYPE_AURA, true));   // already has an edition

    // Aura edition distribution: 50 / 35 / 15
    {
        int counts[CARD_EDITION_COUNT] = { 0 };
        rng_set_seed("AURA");
        for (int i = 0; i < 20000; i++) counts[spectral_poll_guaranteed_edition(RNG_STREAM_EVENT)]++;
        TEST_ASSERT_EQ_INT(counts[CARD_EDITION_BASE] + counts[CARD_EDITION_NEGATIVE], 0);
        TEST_ASSERT_EQ_DBL(counts[CARD_EDITION_FOIL] / 20000.0, 0.50, 0.02);
        TEST_ASSERT_EQ_DBL(counts[CARD_EDITION_HOLOGRAPHIC] / 20000.0, 0.35, 0.02);
        TEST_ASSERT_EQ_DBL(counts[CARD_EDITION_POLYCHROME] / 20000.0, 0.15, 0.02);
    }

    // Wraith: Rare joker, money set to $0; needs room
    setup(2);
    TEST_ASSERT(spectral_can_use(&gs, SPECTRAL_TYPE_WRAITH, false));
    spectral_use(&gs, SPECTRAL_TYPE_WRAITH, &res);
    TEST_ASSERT_EQ_INT(res.create_joker_rarity, JOKER_RARITY_RARE);
    TEST_ASSERT_EQ_INT(gs.wealth, 0);
    setup(5);
    TEST_ASSERT(!spectral_can_use(&gs, SPECTRAL_TYPE_WRAITH, true));
    gs.jokers.jokers[0].edition = CARD_EDITION_NEGATIVE;
    gs.jokers.negative_count = 1;
    TEST_ASSERT(spectral_can_use(&gs, SPECTRAL_TYPE_WRAITH, true));

    // The Soul: Legendary joker, money untouched
    setup(0);
    TEST_ASSERT(spectral_can_use(&gs, SPECTRAL_TYPE_SOUL, false));
    spectral_use(&gs, SPECTRAL_TYPE_SOUL, &res);
    TEST_ASSERT_EQ_INT(res.create_joker_rarity, JOKER_RARITY_LEGENDARY);
    TEST_ASSERT_EQ_INT(gs.wealth, 10);

    // Sigil: every hand card to one suit
    setup(0);
    spectral_use(&gs, SPECTRAL_TYPE_SIGIL, &res);
    for (int i = 1; i < gs.hand.card_count; i++) TEST_ASSERT_EQ_INT(gs.hand.cards[i]->suit, gs.hand.cards[0]->suit);
    TEST_ASSERT_EQ_INT(gs.hand.cards[0]->rank, CARD_RANK_2);   // ranks untouched
    TEST_ASSERT_EQ_INT(gs.run_hand_size_modifier, 0);

    // Ouija: every hand card to one rank, -1 hand size each use
    setup(0);
    spectral_use(&gs, SPECTRAL_TYPE_OUIJA, &res);
    for (int i = 1; i < gs.hand.card_count; i++) TEST_ASSERT_EQ_INT(gs.hand.cards[i]->rank, gs.hand.cards[0]->rank);
    TEST_ASSERT_EQ_INT(gs.hand.cards[1]->suit, 1);           // suits untouched
    TEST_ASSERT_EQ_INT(gs.run_hand_size_modifier, -1);
    spectral_use(&gs, SPECTRAL_TYPE_OUIJA, &res);
    TEST_ASSERT_EQ_INT(gs.run_hand_size_modifier, -2);

    // Ectoplasm: Negative on a random editionless joker; -1, then -2, ... hand size
    setup(2);
    gs.jokers.jokers[0].edition = CARD_EDITION_FOIL;
    TEST_ASSERT(spectral_can_use(&gs, SPECTRAL_TYPE_ECTOPLASM, false));
    spectral_use(&gs, SPECTRAL_TYPE_ECTOPLASM, &res);
    TEST_ASSERT_EQ_INT(gs.jokers.jokers[1].edition, CARD_EDITION_NEGATIVE);
    TEST_ASSERT_EQ_INT(gs.jokers.negative_count, 1);
    TEST_ASSERT_EQ_INT(gs.run_hand_size_modifier, -1);
    TEST_ASSERT(!spectral_can_use(&gs, SPECTRAL_TYPE_ECTOPLASM, false));   // no editionless joker left
    gs.jokers.jokers[gs.jokers.joker_count++].type = JOKER_TYPE_MIME;
    spectral_use(&gs, SPECTRAL_TYPE_ECTOPLASM, &res);
    TEST_ASSERT_EQ_INT(gs.run_hand_size_modifier, -3);           // cumulative ecto_minus

    // Immolate: destroy 5 random hand cards, +$20
    setup(0);
    spectral_use(&gs, SPECTRAL_TYPE_IMMOLATE, &res);
    TEST_ASSERT_EQ_INT(res.destroyed_count, 5);
    TEST_ASSERT_EQ_INT(gs.hand.card_count, 3);
    TEST_ASSERT_EQ_INT(gs.full_deck.card_count, 3);
    TEST_ASSERT_EQ_INT(gs.wealth, 30);
    for (int i = 0; i < res.destroyed_count; i++)
    {
        TEST_ASSERT(!in_refs(&gs.hand, res.destroyed[i]));
        for (int j = i + 1; j < res.destroyed_count; j++) TEST_ASSERT(res.destroyed[i] != res.destroyed[j]);
    }
    setup(0);
    gs.hand.card_count = 3;
    spectral_use(&gs, SPECTRAL_TYPE_IMMOLATE, &res);
    TEST_ASSERT_EQ_INT(res.destroyed_count, 3);
    TEST_ASSERT_EQ_INT(gs.hand.card_count, 0);

    // Ankh: keep one random joker, destroy the rest, add its copy (copy loses Negative)
    setup(3);
    gs.jokers.jokers[0].edition = gs.jokers.jokers[1].edition = gs.jokers.jokers[2].edition = CARD_EDITION_NEGATIVE;
    gs.jokers.negative_count = 3;
    TEST_ASSERT(spectral_can_use(&gs, SPECTRAL_TYPE_ANKH, false));
    spectral_use(&gs, SPECTRAL_TYPE_ANKH, &res);
    TEST_ASSERT_EQ_INT(gs.jokers.joker_count, 2);
    TEST_ASSERT_EQ_INT(gs.jokers.jokers[0].type, gs.jokers.jokers[1].type);
    TEST_ASSERT_EQ_INT(gs.jokers.jokers[0].param1, gs.jokers.jokers[1].param1);  // copies state
    TEST_ASSERT_EQ_INT(gs.jokers.jokers[0].edition, CARD_EDITION_NEGATIVE);
    TEST_ASSERT_EQ_INT(gs.jokers.jokers[1].edition, CARD_EDITION_BASE);
    TEST_ASSERT_EQ_INT(gs.jokers.negative_count, 1);
    setup(0);
    TEST_ASSERT(!spectral_can_use(&gs, SPECTRAL_TYPE_ANKH, false));             // no joker
    setup(5);
    TEST_ASSERT(!spectral_can_use(&gs, SPECTRAL_TYPE_ANKH, false));             // no room for the copy

    // Hex: Polychrome on a random editionless joker, destroy all others
    setup(3);
    gs.jokers.jokers[0].edition = CARD_EDITION_FOIL;
    gs.jokers.jokers[2].edition = CARD_EDITION_HOLOGRAPHIC;
    spectral_use(&gs, SPECTRAL_TYPE_HEX, &res);
    TEST_ASSERT_EQ_INT(gs.jokers.joker_count, 1);
    TEST_ASSERT_EQ_INT(gs.jokers.jokers[0].type, JOKER_TYPE_JOKER + 1);
    TEST_ASSERT_EQ_INT(gs.jokers.jokers[0].edition, CARD_EDITION_POLYCHROME);
    TEST_ASSERT_EQ_INT(gs.run_hand_size_modifier, 0);    // Hex has no hand size cost

    // Cryptid: 2 exact copies of the selected card
    setup(0);
    gs.hand.cards[4]->seal = CARD_SEAL_RED;
    gs.hand.cards[4]->enhancement = CARD_ENHANCEMENT_GLASS;
    gs.hand.cards[4]->edition = CARD_EDITION_HOLOGRAPHIC;
    select_card(4);
    TEST_ASSERT(spectral_can_use(&gs, SPECTRAL_TYPE_CRYPTID, true));
    spectral_use(&gs, SPECTRAL_TYPE_CRYPTID, &res);
    TEST_ASSERT_EQ_INT(res.created_count, 2);
    TEST_ASSERT_EQ_INT(gs.hand.card_count, 10);
    TEST_ASSERT_EQ_INT(gs.full_deck.card_count, 10);
    for (int i = 0; i < 2; i++)
    {
        TEST_ASSERT_EQ_INT(res.created[i]->rank, CARD_RANK_6);
        TEST_ASSERT_EQ_INT(res.created[i]->seal, CARD_SEAL_RED);
        TEST_ASSERT_EQ_INT(res.created[i]->enhancement, CARD_ENHANCEMENT_GLASS);
        TEST_ASSERT_EQ_INT(res.created[i]->edition, CARD_EDITION_HOLOGRAPHIC);
        TEST_ASSERT(!res.created[i]->selected);
    }
    TEST_ASSERT_EQ_INT(gs.selected_cards_count, 0);

    // Black Hole: always usable, levels every hand (applied by the game layer)
    setup(0);
    TEST_ASSERT(spectral_can_use(&gs, SPECTRAL_TYPE_BLACK_HOLE, false));
    spectral_use(&gs, SPECTRAL_TYPE_BLACK_HOLE, &res);
    TEST_ASSERT(res.level_up_all_hands);

    // Pack pick: regular pool unless the 0.3% hidden roll hits; no duplicates
    {
        rng_set_seed("PACKS");
        int hidden = 0;
        for (int i = 0; i < 20000; i++)
        {
            int excluded[1] = { SPECTRAL_TYPE_HEX };
            int type = spectral_pick_pack_type(excluded, 1);
            TEST_ASSERT(type != SPECTRAL_TYPE_HEX);
            TEST_ASSERT(type >= 0 && type < SPECTRAL_TYPE_COUNT);
            if (type >= SPECTRAL_TYPE_POOL_COUNT) hidden++;
        }
        // two independent 0.3% rolls: ~0.6% of picks
        TEST_ASSERT(hidden > 60 && hidden < 200);
    }

    printf("test_spectrals: %s\n", g_test_failures == 0 ? "OK" : "FAILED");
    return g_test_failures;
}
