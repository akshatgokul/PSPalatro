// tests/test_decks.c — all 15 vanilla Balatro Decks.

#include "tests.h"
#include "../src/core/decks.h"
#include "../src/core/vouchers.h"
#include "../src/core/tags.h"
#include "../src/core/rng.h"

static struct GameState s_state;

static void init_deck_run(int deck_type, const char *seed)
{
    memset(&s_state, 0, sizeof(s_state));
    rng_set_seed(seed);
    s_state.ante = 1;
    s_state.selected_deck = deck_type;
    s_state.total_hands = 4;
    s_state.total_discards = 3;
    s_state.wealth = 4;
    s_state.base_hand_size = 8;
    s_state.joker_slots = 5;
    s_state.consumable_slots = 2;
    s_state.shop.total_items = 2;
    s_state.shop.total_boosters = 2;
    s_state.shop.reroll_cost = 5;
    voucher_init_run(&s_state);
    tag_init_run(&s_state);
    deck_build_full_deck(&s_state);
    deck_apply_to_run(&s_state);
}

int test_decks(void)
{
    g_test_failures = 0;

    // ---------- Table integrity ----------
    {
        for (int i = 0; i < DECK_TYPE_COUNT; i++)
        {
            TEST_ASSERT_EQ_INT(g_deck_defs[i].type, i);
            TEST_ASSERT(g_deck_defs[i].name != NULL);
        }
    }

    // ---------- 1. Red Deck (+1 discard) ----------
    {
        init_deck_run(DECK_RED, "DRED");
        TEST_ASSERT_EQ_INT(s_state.total_discards, 4);
        TEST_ASSERT_EQ_INT(s_state.total_hands, 4);
        TEST_ASSERT_EQ_INT(s_state.full_deck.card_count, 52);
    }

    // ---------- 2. Blue Deck (+1 hand) ----------
    {
        init_deck_run(DECK_BLUE, "DBLUE");
        TEST_ASSERT_EQ_INT(s_state.total_hands, 5);
        TEST_ASSERT_EQ_INT(s_state.total_discards, 3);
    }

    // ---------- 3. Yellow Deck (+$10) ----------
    {
        init_deck_run(DECK_YELLOW, "DYEL");
        TEST_ASSERT_EQ_INT(s_state.wealth, 14);
    }

    // ---------- 4. Green Deck (no interest, $2/hand, $1/discard) ----------
    {
        init_deck_run(DECK_GREEN, "DGRN");
        TEST_ASSERT(!deck_has_interest(&s_state));
        TEST_ASSERT_EQ_INT(deck_money_per_hand(&s_state), 2);
        TEST_ASSERT_EQ_INT(deck_money_per_discard(&s_state), 1);

        // Non-green baseline
        init_deck_run(DECK_RED, "DRED2");
        TEST_ASSERT(deck_has_interest(&s_state));
        TEST_ASSERT_EQ_INT(deck_money_per_hand(&s_state), 1);
        TEST_ASSERT_EQ_INT(deck_money_per_discard(&s_state), 0);
    }

    // ---------- 5. Black Deck (+1 joker slot, -1 hand) ----------
    {
        init_deck_run(DECK_BLACK, "DBLK");
        TEST_ASSERT_EQ_INT(s_state.joker_slots, 6);
        TEST_ASSERT_EQ_INT(s_state.total_hands, 3);
    }

    // ---------- 6. Magic Deck (Crystal Ball + 2x The Fool) ----------
    {
        init_deck_run(DECK_MAGIC, "DMAG");
        TEST_ASSERT(voucher_is_owned(&s_state, VOUCHER_CRYSTAL_BALL));
        TEST_ASSERT_EQ_INT(s_state.consumable_slots, 3);
        TEST_ASSERT_EQ_INT(s_state.consumables.item_count, 2);
        TEST_ASSERT_EQ_INT(s_state.consumables.items[0].type, ITEM_TYPE_TAROT);
        TEST_ASSERT_EQ_INT(s_state.consumables.items[0].tarot.type, TAROT_TYPE_FOOL);
        TEST_ASSERT_EQ_INT(s_state.consumables.items[1].type, ITEM_TYPE_TAROT);
        TEST_ASSERT_EQ_INT(s_state.consumables.items[1].tarot.type, TAROT_TYPE_FOOL);
        TEST_ASSERT(s_state.current_ante_voucher != VOUCHER_CRYSTAL_BALL);
    }

    // ---------- 7. Nebula Deck (Telescope, -1 consumable slot) ----------
    {
        init_deck_run(DECK_NEBULA, "DNEB");
        TEST_ASSERT(voucher_is_owned(&s_state, VOUCHER_TELESCOPE));
        TEST_ASSERT_EQ_INT(s_state.consumable_slots, 1);
        TEST_ASSERT(s_state.current_ante_voucher != VOUCHER_TELESCOPE);
    }

    // ---------- 8. Ghost Deck (spectral_rate = 2.0, starts with Hex) ----------
    {
        init_deck_run(DECK_GHOST, "DGHO");
        TEST_ASSERT_EQ_DBL(deck_spectral_rate(&s_state), 2.0, 0.001);
        TEST_ASSERT_EQ_INT(s_state.consumables.item_count, 1);
        TEST_ASSERT_EQ_INT(s_state.consumables.items[0].type, ITEM_TYPE_SPECTRAL);
        TEST_ASSERT_EQ_INT(s_state.consumables.items[0].spectral.type, SPECTRAL_TYPE_HEX);

        // Spectrals actually roll in shop with Ghost Deck rate
        int spectrals = 0;
        for (int i = 0; i < 600; i++)
        {
            if (voucher_roll_shop_item_type(&s_state, deck_spectral_rate(&s_state)) == ITEM_TYPE_SPECTRAL)
            {
                spectrals++;
            }
        }
        TEST_ASSERT(spectrals > 10);
    }

    // ---------- 9. Abandoned Deck (40 cards, no J/Q/K) ----------
    {
        init_deck_run(DECK_ABANDONED, "DABN");
        TEST_ASSERT_EQ_INT(s_state.full_deck.card_count, 40);
        for (int i = 0; i < s_state.full_deck.card_count; i++)
        {
            int r = s_state.full_deck.cards[i]->rank;
            TEST_ASSERT(r != CARD_RANK_JACK && r != CARD_RANK_QUEEN && r != CARD_RANK_KING);
        }
    }

    // ---------- 10. Checkered Deck (26 Spades, 26 Hearts) ----------
    {
        init_deck_run(DECK_CHECKERED, "DCHK");
        TEST_ASSERT_EQ_INT(s_state.full_deck.card_count, 52);
        int spades = 0, hearts = 0;
        for (int i = 0; i < 52; i++)
        {
            int suit = s_state.full_deck.cards[i]->suit;
            TEST_ASSERT(suit == CARD_SUIT_SPADES || suit == CARD_SUIT_HEARTS);
            if (suit == CARD_SUIT_SPADES) spades++;
            if (suit == CARD_SUIT_HEARTS) hearts++;
        }
        TEST_ASSERT_EQ_INT(spades, 26);
        TEST_ASSERT_EQ_INT(hearts, 26);
    }

    // ---------- 11. Zodiac Deck (Tarot Merchant, Planet Merchant, Overstock) ----------
    {
        init_deck_run(DECK_ZODIAC, "DZOD");
        TEST_ASSERT(voucher_is_owned(&s_state, VOUCHER_TAROT_MERCHANT));
        TEST_ASSERT(voucher_is_owned(&s_state, VOUCHER_PLANET_MERCHANT));
        TEST_ASSERT(voucher_is_owned(&s_state, VOUCHER_OVERSTOCK));
        TEST_ASSERT_EQ_INT(s_state.shop.total_items, 3);
        TEST_ASSERT_EQ_DBL(voucher_tarot_rate(&s_state), 9.6, 0.001);
        TEST_ASSERT_EQ_DBL(voucher_planet_rate(&s_state), 9.6, 0.001);
    }

    // ---------- 12. Painted Deck (+2 hand size, -1 joker slot) ----------
    {
        init_deck_run(DECK_PAINTED, "DPNT");
        TEST_ASSERT_EQ_INT(s_state.base_hand_size, 10);
        TEST_ASSERT_EQ_INT(s_state.joker_slots, 4);
    }

    // ---------- 13. Anaglyph Deck (Double Tag on Boss defeat) ----------
    {
        init_deck_run(DECK_ANAGLYPH, "DANA");
        TEST_ASSERT_EQ_INT(s_state.double_tags, 0);
        TEST_ASSERT(deck_on_boss_defeat(&s_state));
        TEST_ASSERT_EQ_INT(s_state.double_tags, 1);
        TEST_ASSERT_EQ_INT(s_state.active_tag_count, 1);
        TEST_ASSERT_EQ_INT(s_state.active_tags[0].type, TAG_DOUBLE);

        // Other decks don't grant Double Tag on boss defeat
        init_deck_run(DECK_RED, "DANA2");
        TEST_ASSERT(!deck_on_boss_defeat(&s_state));
        TEST_ASSERT_EQ_INT(s_state.double_tags, 0);
    }

    // ---------- 14. Plasma Deck (balance chips/mult + 2x blind scaling) ----------
    {
        init_deck_run(DECK_PLASMA, "DPLS");
        TEST_ASSERT_EQ_DBL(deck_ante_scaling(&s_state), 2.0, 0.001);

        double chips = 100.0, mult = 10.0;
        TEST_ASSERT(deck_plasma_balance(&s_state, &chips, &mult));
        TEST_ASSERT_EQ_DBL(chips, 55.0, 0.001);
        TEST_ASSERT_EQ_DBL(mult, 55.0, 0.001);

        // Odd sum floors: (101 + 10) / 2 = 55.5 -> 55
        chips = 101.0; mult = 10.0;
        TEST_ASSERT(deck_plasma_balance(&s_state, &chips, &mult));
        TEST_ASSERT_EQ_DBL(chips, 55.0, 0.001);
        TEST_ASSERT_EQ_DBL(mult, 55.0, 0.001);

        // Non-plasma does not balance
        init_deck_run(DECK_RED, "DPLS2");
        TEST_ASSERT_EQ_DBL(deck_ante_scaling(&s_state), 1.0, 0.001);
        chips = 100.0; mult = 10.0;
        TEST_ASSERT(!deck_plasma_balance(&s_state, &chips, &mult));
        TEST_ASSERT_EQ_DBL(chips, 100.0, 0.001);
        TEST_ASSERT_EQ_DBL(mult, 10.0, 0.001);
    }

    // ---------- 15. Erratic Deck (52 seeded random cards, reproducible) ----------
    {
        init_deck_run(DECK_ERRATIC, "DERRATIC");
        TEST_ASSERT_EQ_INT(s_state.full_deck.card_count, 52);

        uint8_t ranks_a[52], suits_a[52];
        bool differs_from_standard = false;
        for (int i = 0; i < 52; i++)
        {
            ranks_a[i] = s_state.full_deck.cards[i]->rank;
            suits_a[i] = s_state.full_deck.cards[i]->suit;
            TEST_ASSERT(ranks_a[i] < CARD_RANK_COUNT);
            TEST_ASSERT(suits_a[i] < 4);
            if (ranks_a[i] != (uint8_t)(i % 13) || suits_a[i] != (uint8_t)(i / 13))
            {
                differs_from_standard = true;
            }
        }
        TEST_ASSERT(differs_from_standard);

        // Same seed reproduces the exact same Erratic Deck
        init_deck_run(DECK_ERRATIC, "DERRATIC");
        for (int i = 0; i < 52; i++)
        {
            TEST_ASSERT_EQ_INT(s_state.full_deck.cards[i]->rank, ranks_a[i]);
            TEST_ASSERT_EQ_INT(s_state.full_deck.cards[i]->suit, suits_a[i]);
        }
    }

    if (g_test_failures == 0) printf("test_decks: OK\n");
    return g_test_failures;
}
