// tests/test_save.c — versioned serialization round-trip, checksum, versioning.

#include "tests.h"
#include <string.h>
#include "../src/core/save.h"

static struct GameState g_save_state_a;
static struct GameState g_save_state_b;

int test_save(void)
{
    g_test_failures = 0;

    // ---------- build a representative run state ----------
    memset(&g_save_state_a, 0, sizeof(g_save_state_a));
    memset(&g_save_state_b, 0, sizeof(g_save_state_b));

    rng_set_seed("ROUNDTRIP");

    g_save_state_a.ante = 3;
    g_save_state_a.blind = GAME_BLIND_LARGE;
    g_save_state_a.round = 17;
    g_save_state_a.total_hands = 5;
    g_save_state_a.total_discards = 4;
    g_save_state_a.wealth = 42;
    g_save_state_a.joker_slots = 5;
    g_save_state_a.consumable_slots = 2;
    g_save_state_a.base_hand_size = 8;
    g_save_state_a.ante_score_scaling = 1;
    g_save_state_a.stage = GAME_STAGE_BLINDS;
    g_save_state_a.sub_stage = GAME_SUBSTAGE_BLINDS_DEFAULT;

    for (int i = 0; i < GAME_POKER_HAND_COUNT; i++)
    {
        g_save_state_a.poker_hand_base_chips[i] = 40 + i;
        g_save_state_a.poker_hand_base_mult[i] = 4 + i;
        g_save_state_a.poker_hand_level[i] = 1 + (i % 3);
    }

    // jokers: one plain, one foil with a sell bonus
    g_save_state_a.jokers.joker_count = 2;
    g_save_state_a.jokers.negative_count = 1;
    g_save_state_a.jokers.jokers[0].type = JOKER_TYPE_JOKER;
    g_save_state_a.jokers.jokers[0].edition = CARD_EDITION_BASE;
    g_save_state_a.jokers.jokers[0].param1 = 7;
    g_save_state_a.jokers.jokers[0].value = 2;
    g_save_state_a.jokers.jokers[0].sell_bonus = 0;
    g_save_state_a.jokers.jokers[1].type = JOKER_TYPE_EGG;
    g_save_state_a.jokers.jokers[1].edition = CARD_EDITION_FOIL;
    g_save_state_a.jokers.jokers[1].param1 = 4;
    g_save_state_a.jokers.jokers[1].value = 4;
    g_save_state_a.jokers.jokers[1].sell_bonus = 6;

    // consumables
    g_save_state_a.consumables.item_count = 2;
    g_save_state_a.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_save_state_a.consumables.items[0].tarot.type = TAROT_TYPE_SUN;
    g_save_state_a.consumables.items[0].tarot.edition = 0;
    g_save_state_a.consumables.items[1].type = ITEM_TYPE_PLANET;
    g_save_state_a.consumables.items[1].planet.type = PLANET_TYPE_PLUTO;
    g_save_state_a.consumables.items[1].planet.edition = 1;

    // 52-card deck
    g_save_state_a.all_cards.card_count = 52;
    int card_index = 0;
    for (int suit = 0; suit < 4; suit++)
    {
        for (int rank = 0; rank < 13; rank++)
        {
            struct Card *card = &g_save_state_a.all_cards.cards[card_index];
            card->rank = (uint8_t)rank;
            card->suit = (uint8_t)suit;
            card->enhancement = CARD_ENHANCEMENT_NONE;
            card->edition = CARD_EDITION_BASE;
            card->seal = CARD_SEAL_NONE;
            card->extra_chips = 0;
            card->selected = false;

            g_save_state_a.full_deck.cards[card_index] = card;
            card_index++;
        }
    }
    g_save_state_a.full_deck.card_count = 52;

    // mutate a couple of cards and shuffle the current deck
    g_save_state_a.all_cards.cards[0].enhancement = CARD_ENHANCEMENT_STEEL;
    g_save_state_a.all_cards.cards[1].seal = CARD_SEAL_GOLD;
    g_save_state_a.all_cards.cards[2].extra_chips = 30;
    g_save_state_a.all_cards.cards[3].edition = CARD_EDITION_POLYCHROME;

    g_save_state_a.current_deck.card_count = 50;
    for (int i = 0; i < 50; i++)
    {
        g_save_state_a.current_deck.cards[i] = g_save_state_a.full_deck.cards[i + 2];
    }

    g_save_state_a.last_used_consumable_item_type = ITEM_TYPE_TAROT;
    g_save_state_a.last_used_consumable_tarot_planet_type = TAROT_TYPE_MOON;

    g_save_state_a.stats.cards_played = 123;
    g_save_state_a.stats.cards_discarded = 45;
    g_save_state_a.stats.max_score = 98765.5;
    g_save_state_a.stats.most_played_poker_hand = GAME_POKER_HAND_PAIR;
    g_save_state_a.stats.cards_purchased = 6;
    g_save_state_a.stats.times_rerolled = 9;
    g_save_state_a.stats.poker_hands_played[GAME_POKER_HAND_FLUSH] = 3;

    g_save_state_a.flush_five_enabled = true;
    g_save_state_a.flush_house_enabled = true;
    g_save_state_a.five_of_a_kind_enabled = false;

    // consume some rng so stream states are non-trivial
    (void)rng_next(RNG_STREAM_JOKER);
    (void)rng_next(RNG_STREAM_EVENT);
    (void)rng_range(RNG_STREAM_OTHER, 0, 999);

    // ---------- serialize / deserialize ----------
    size_t size = save_serialized_size(&g_save_state_a);
    TEST_ASSERT(size > 1000);

    unsigned char *buffer = malloc(size);
    TEST_ASSERT(buffer != NULL);
    if (buffer == NULL) return g_test_failures;

    TEST_ASSERT(save_serialize(&g_save_state_a, buffer, size));

    TEST_ASSERT(save_deserialize(&g_save_state_b, buffer, size));

    // ---------- verify the round trip ----------
    TEST_ASSERT_STR_EQ(rng_get_seed(), "ROUNDTRIP");
    TEST_ASSERT_EQ_INT(g_save_state_b.ante, 3);
    TEST_ASSERT_EQ_INT(g_save_state_b.blind, GAME_BLIND_LARGE);
    TEST_ASSERT_EQ_INT(g_save_state_b.round, 17);
    TEST_ASSERT_EQ_INT(g_save_state_b.total_hands, 5);
    TEST_ASSERT_EQ_INT(g_save_state_b.wealth, 42);
    TEST_ASSERT_EQ_INT(g_save_state_b.joker_slots, 5);
    TEST_ASSERT_EQ_INT(g_save_state_b.base_hand_size, 8);
    TEST_ASSERT_EQ_INT(g_save_state_b.ante_score_scaling, 1);
    TEST_ASSERT_EQ_INT(g_save_state_b.stage, GAME_STAGE_BLINDS);

    TEST_ASSERT_EQ_INT(g_save_state_b.poker_hand_base_chips[5], 45);
    TEST_ASSERT_EQ_INT(g_save_state_b.poker_hand_level[7], 1 + (7 % 3));

    TEST_ASSERT_EQ_INT(g_save_state_b.jokers.joker_count, 2);
    TEST_ASSERT_EQ_INT(g_save_state_b.jokers.negative_count, 1);
    TEST_ASSERT_EQ_INT(g_save_state_b.jokers.jokers[1].type, JOKER_TYPE_EGG);
    TEST_ASSERT_EQ_INT(g_save_state_b.jokers.jokers[1].edition, CARD_EDITION_FOIL);
    TEST_ASSERT_EQ_INT(g_save_state_b.jokers.jokers[1].param1, 4);
    TEST_ASSERT_EQ_INT(g_save_state_b.jokers.jokers[1].sell_bonus, 6);

    TEST_ASSERT_EQ_INT(g_save_state_b.consumables.item_count, 2);
    TEST_ASSERT_EQ_INT(g_save_state_b.consumables.items[0].tarot.type, TAROT_TYPE_SUN);
    TEST_ASSERT_EQ_INT(g_save_state_b.consumables.items[1].planet.type, PLANET_TYPE_PLUTO);
    TEST_ASSERT_EQ_INT(g_save_state_b.consumables.items[1].planet.edition, 1);

    TEST_ASSERT_EQ_INT(g_save_state_b.all_cards.card_count, 52);
    TEST_ASSERT_EQ_INT(g_save_state_b.all_cards.cards[0].enhancement, CARD_ENHANCEMENT_STEEL);
    TEST_ASSERT_EQ_INT(g_save_state_b.all_cards.cards[1].seal, CARD_SEAL_GOLD);
    TEST_ASSERT_EQ_INT(g_save_state_b.all_cards.cards[2].extra_chips, 30);
    TEST_ASSERT_EQ_INT(g_save_state_b.all_cards.cards[3].edition, CARD_EDITION_POLYCHROME);

    // deck pointers rebuilt to the same cards
    TEST_ASSERT_EQ_INT(g_save_state_b.full_deck.card_count, 52);
    TEST_ASSERT(g_save_state_b.full_deck.cards[10] == &g_save_state_b.all_cards.cards[10]);
    TEST_ASSERT_EQ_INT(g_save_state_b.current_deck.card_count, 50);
    TEST_ASSERT(g_save_state_b.current_deck.cards[0] == &g_save_state_b.all_cards.cards[2]);

    TEST_ASSERT_EQ_INT(g_save_state_b.last_used_consumable_tarot_planet_type, TAROT_TYPE_MOON);
    TEST_ASSERT_EQ_INT(g_save_state_b.stats.cards_played, 123);
    TEST_ASSERT_EQ_DBL(g_save_state_b.stats.max_score, 98765.5, 1e-9);
    TEST_ASSERT_EQ_INT(g_save_state_b.stats.poker_hands_played[GAME_POKER_HAND_FLUSH], 3);
    TEST_ASSERT(g_save_state_b.flush_five_enabled);
    TEST_ASSERT(!g_save_state_b.five_of_a_kind_enabled);

    // rng continues identically after load: capture the post-serialize draws,
    // then re-load (which restores stream state to serialize time) and repeat
    uint64_t expected_joker_next = rng_next(RNG_STREAM_JOKER);
    uint64_t expected_event_next = rng_next(RNG_STREAM_EVENT);
    TEST_ASSERT(save_deserialize(&g_save_state_b, buffer, size));
    TEST_ASSERT_EQ_INT((int)rng_next(RNG_STREAM_JOKER), (int)expected_joker_next);
    TEST_ASSERT_EQ_INT((int)rng_next(RNG_STREAM_EVENT), (int)expected_event_next);

    // ---------- corruption detection ----------
    // bad magic
    {
        unsigned char *bad = malloc(size);
        memcpy(bad, buffer, size);
        bad[0] = 'X';
        TEST_ASSERT(!save_deserialize(&g_save_state_b, bad, size));
        free(bad);
    }
    // bad version
    {
        unsigned char *bad = malloc(size);
        memcpy(bad, buffer, size);
        bad[8] = 0xFF; bad[9] = 0xFF; bad[10] = 0xFF; bad[11] = 0xFF;
        TEST_ASSERT(!save_deserialize(&g_save_state_b, bad, size));
        free(bad);
    }
    // corrupted payload (checksum must catch it)
    {
        unsigned char *bad = malloc(size);
        memcpy(bad, buffer, size);
        bad[100] ^= 0x5A;
        TEST_ASSERT(!save_deserialize(&g_save_state_b, bad, size));
        free(bad);
    }
    // truncated buffer
    TEST_ASSERT(!save_deserialize(&g_save_state_b, buffer, size / 2));

    // buffer too small to serialize
    TEST_ASSERT(!save_serialize(&g_save_state_a, buffer, 64));

    free(buffer);

    // ---------- file round trip ----------
    {
        const char *path = "tests_save_tmp.dat";
        TEST_ASSERT(save_game_state_to_file(&g_save_state_a, path));

        memset(&g_save_state_b, 0, sizeof(g_save_state_b));
        TEST_ASSERT(save_load_game_state_from_file(&g_save_state_b, path));
        TEST_ASSERT_EQ_INT(g_save_state_b.ante, 3);
        TEST_ASSERT_EQ_INT(g_save_state_b.jokers.jokers[1].sell_bonus, 6);
        remove(path);
    }

    if (g_test_failures == 0) printf("test_save: OK\n");
    return g_test_failures;
}
