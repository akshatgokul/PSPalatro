// tests/test_blinds.c — unit tests for the Boss Blind framework and all 28
// boss effects (src/core/blinds.c).

#include "tests.h"
#include "../src/core/blinds.h"
#include "../src/core/rng.h"

static struct GameState g_bs;

static const struct PlanetType g_test_planets[PLANET_TYPE_COUNT] = {
    { PLANET_TYPE_PLUTO,    "Pluto",    GAME_POKER_HAND_HIGH_CARD,       1, 10, 0, 0 },
    { PLANET_TYPE_MERCURY,  "Mercury",  GAME_POKER_HAND_PAIR,            1, 15, 0, 0 },
    { PLANET_TYPE_URANUS,   "Uranus",   GAME_POKER_HAND_TWO_PAIR,        1, 20, 0, 0 },
    { PLANET_TYPE_VENUS,    "Venus",    GAME_POKER_HAND_THREE_OF_A_KIND, 2, 20, 0, 0 },
    { PLANET_TYPE_SATURN,   "Saturn",   GAME_POKER_HAND_STRAIGHT,        2, 30, 0, 0 }, // balatro_src/game.lua:1955
    { PLANET_TYPE_JUPITER,  "Jupiter",  GAME_POKER_HAND_FLUSH,           2, 15, 0, 0 },
    { PLANET_TYPE_EARTH,    "Earth",    GAME_POKER_HAND_FULL_HOUSE,      2, 25, 0, 0 },
    { PLANET_TYPE_MARS,     "Mars",     GAME_POKER_HAND_FOUR_OF_A_KIND,  3, 30, 0, 0 },
    { PLANET_TYPE_NEPTUNE,  "Neptune",  GAME_POKER_HAND_STRAIGHT_FLUSH,  3, 40, 0, 0 }, // balatro_src/game.lua:1951
    { PLANET_TYPE_PLANET_X, "Planet X", GAME_POKER_HAND_FIVE_OF_A_KIND,  3, 35, 0, 0 },
    { PLANET_TYPE_CERES,    "Ceres",    GAME_POKER_HAND_FLUSH_HOUSE,     3, 40, 0, 0 }, // balatro_src/game.lua:1949
    { PLANET_TYPE_ERIS,     "Eris",     GAME_POKER_HAND_FLUSH_FIVE,      3, 40, 0, 0 }, // balatro_src/game.lua:1948
};

static void init_state_for_boss(int boss_type, float mult, bool showdown)
{
    memset(&g_bs, 0, sizeof(g_bs));
    g_bs.stage = GAME_STAGE_INGAME;
    g_bs.ante = showdown ? 8 : 2;
    g_bs.blind = 2; // Boss slot
    g_bs.current_blinds[2].type = boss_type;
    g_bs.current_blinds[2].boss = true;
    g_bs.current_blinds[2].showdown = showdown;
    g_bs.current_blinds[2].mult = mult;
    g_bs.current_hands = 4;
    g_bs.current_discards = 3;
    g_bs.wealth = 20;
    g_bs.base_hand_size = 8;

    // 52-card standard deck
    int idx = 0;
    for (int s = 0; s < 4; s++)
    {
        for (int r = 0; r < 13; r++)
        {
            g_bs.all_cards.cards[idx].suit = (uint8_t)s;
            g_bs.all_cards.cards[idx].rank = (uint8_t)r;
            g_bs.full_deck.cards[idx] = &g_bs.all_cards.cards[idx];
            g_bs.current_deck.cards[idx] = &g_bs.all_cards.cards[idx];
            idx++;
        }
    }
    g_bs.all_cards.card_count = 52;
    g_bs.full_deck.card_count = 52;
    g_bs.current_deck.card_count = 52;

    for (int h = 1; h < GAME_POKER_HAND_COUNT; h++)
    {
        g_bs.poker_hand_level[h] = 1;
        g_bs.poker_hand_base_chips[h] = 10 * h;
        g_bs.poker_hand_base_mult[h] = h;
    }
}

int test_blinds(void)
{
    g_test_failures = 0;
    rng_set_seed("BLINDTST");

    // ---------- 1. Non-repeating boss selection & Showdown on Ante 8 ----------
    {
        struct BlindType types[GAME_BLIND_TYPE_COUNT];
        memset(types, 0, sizeof(types));
        for (int i = 0; i < GAME_BLIND_TYPE_COUNT; i++)
        {
            types[i].type = i;
            types[i].boss = (i >= 2);
            types[i].min = 1;
            types[i].showdown = (i == GAME_BLIND_CERULEAN_BELL || i == GAME_BLIND_VERDANT_LEAF ||
                                 i == GAME_BLIND_VIOLET_VESSEL || i == GAME_BLIND_AMBER_ACORN ||
                                 i == GAME_BLIND_CRIMSON_HEART);
        }

        bool used[GAME_BLIND_TYPE_COUNT] = { false };
        // Pick 5 showdown bosses on ante 8 -> all 5 must be unique before reset
        bool seen[GAME_BLIND_TYPE_COUNT] = { false };
        for (int k = 0; k < 5; k++)
        {
            int b = blind_pick_boss(used, 8, types);
            TEST_ASSERT(types[b].showdown);
            TEST_ASSERT(!seen[b]);
            seen[b] = true;
        }
        // 6th pick resets the showdown cycle and succeeds
        int b6 = blind_pick_boss(used, 8, types);
        TEST_ASSERT(types[b6].showdown);
    }

    // ---------- 2. Suit & Face debuffs (Club, Goad, Window, Head, Plant) ----------
    {
        const int bosses[4] = { GAME_BLIND_HEAD, GAME_BLIND_CLUB, GAME_BLIND_WINDOW, GAME_BLIND_GOAD };
        for (int s = 0; s < 4; s++)
        {
            init_state_for_boss(bosses[s], 2.0f, false);
            blind_on_start(&g_bs, false, false);
            for (int i = 0; i < 52; i++)
            {
                TEST_ASSERT(g_bs.all_cards.cards[i].debuffed == (g_bs.all_cards.cards[i].suit == s));
            }
            // Smeared Joker merges red/black suits
            blind_refresh_all_debuffs(&g_bs, true, false);
            for (int i = 0; i < 52; i++)
            {
                TEST_ASSERT(g_bs.all_cards.cards[i].debuffed == ((g_bs.all_cards.cards[i].suit & 1) == (s & 1)));
            }
            // Disabling clears all debuffs
            TEST_ASSERT(blind_disable(&g_bs, true, false));
            for (int i = 0; i < 52; i++) TEST_ASSERT(!g_bs.all_cards.cards[i].debuffed);
        }

        // The Plant: all face cards debuffed (and all cards with Pareidolia)
        init_state_for_boss(GAME_BLIND_PLANT, 2.0f, false);
        blind_on_start(&g_bs, false, false);
        int debuffed = 0;
        for (int i = 0; i < 52; i++) if (g_bs.all_cards.cards[i].debuffed) debuffed++;
        TEST_ASSERT_EQ_INT(debuffed, 12); // J, Q, K x 4 suits
        blind_refresh_all_debuffs(&g_bs, false, true);
        debuffed = 0;
        for (int i = 0; i < 52; i++) if (g_bs.all_cards.cards[i].debuffed) debuffed++;
        TEST_ASSERT_EQ_INT(debuffed, 52);
    }

    // ---------- 3. The Pillar ----------
    {
        init_state_for_boss(GAME_BLIND_PILLAR, 2.0f, false);
        g_bs.all_cards.cards[0].played_this_ante = true;
        g_bs.all_cards.cards[5].played_this_ante = true;
        blind_on_start(&g_bs, false, false);
        TEST_ASSERT(g_bs.all_cards.cards[0].debuffed);
        TEST_ASSERT(!g_bs.all_cards.cards[1].debuffed);
        TEST_ASSERT(g_bs.all_cards.cards[5].debuffed);
        blind_on_new_ante(&g_bs);
        blind_refresh_all_debuffs(&g_bs, false, false);
        TEST_ASSERT(!g_bs.all_cards.cards[0].debuffed);
        TEST_ASSERT(!g_bs.all_cards.cards[5].debuffed);
    }

    // ---------- 4. Verdant Leaf ----------
    {
        init_state_for_boss(GAME_BLIND_VERDANT_LEAF, 2.0f, true);
        blind_on_start(&g_bs, false, false);
        for (int i = 0; i < 52; i++) TEST_ASSERT(g_bs.all_cards.cards[i].debuffed);
        blind_disable(&g_bs, false, false);
        for (int i = 0; i < 52; i++) TEST_ASSERT(!g_bs.all_cards.cards[i].debuffed);
    }

    // ---------- 5. The Water, The Needle, The Manacle, The Wall, Violet Vessel ----------
    {
        init_state_for_boss(GAME_BLIND_WATER, 2.0f, false);
        blind_on_start(&g_bs, false, false);
        TEST_ASSERT_EQ_INT(g_bs.current_discards, 0);
        blind_disable(&g_bs, false, false);
        TEST_ASSERT_EQ_INT(g_bs.current_discards, 3);

        init_state_for_boss(GAME_BLIND_NEEDLE, 1.0f, false);
        blind_on_start(&g_bs, false, false);
        TEST_ASSERT_EQ_INT(g_bs.current_hands, 1);
        blind_disable(&g_bs, false, false);
        TEST_ASSERT_EQ_INT(g_bs.current_hands, 4);

        init_state_for_boss(GAME_BLIND_MANACLE, 2.0f, false);
        blind_on_start(&g_bs, false, false);
        TEST_ASSERT(g_bs.blind_state.manacle_active);
        blind_disable(&g_bs, false, false);
        TEST_ASSERT(!g_bs.blind_state.manacle_active);

        init_state_for_boss(GAME_BLIND_WALL, 4.0f, false);
        blind_on_start(&g_bs, false, false);
        TEST_ASSERT_EQ_DBL(blind_effective_score(&g_bs, 1000.0), 4000.0, 1e-6);
        blind_disable(&g_bs, false, false);
        TEST_ASSERT_EQ_DBL(blind_effective_score(&g_bs, 1000.0), 2000.0, 1e-6);

        init_state_for_boss(GAME_BLIND_VIOLET_VESSEL, 6.0f, true);
        blind_on_start(&g_bs, false, false);
        TEST_ASSERT_EQ_DBL(blind_effective_score(&g_bs, 1000.0), 6000.0, 1e-6);
        blind_disable(&g_bs, false, false);
        TEST_ASSERT_EQ_DBL(blind_effective_score(&g_bs, 1000.0), 2000.0, 1e-6);
    }

    // ---------- 6. The Psychic, The Eye, The Mouth ----------
    {
        init_state_for_boss(GAME_BLIND_PSYCHIC, 2.0f, false);
        blind_on_start(&g_bs, false, false);
        TEST_ASSERT(blind_debuff_hand(&g_bs, GAME_POKER_HAND_PAIR, 4, g_test_planets, false));
        TEST_ASSERT(g_bs.blind_state.triggered);
        g_bs.blind_state.triggered = false;
        TEST_ASSERT(!blind_debuff_hand(&g_bs, GAME_POKER_HAND_PAIR, 5, g_test_planets, false));
        TEST_ASSERT(!g_bs.blind_state.triggered);

        init_state_for_boss(GAME_BLIND_EYE, 2.0f, false);
        blind_on_start(&g_bs, false, false);
        TEST_ASSERT(!blind_debuff_hand(&g_bs, GAME_POKER_HAND_PAIR, 2, g_test_planets, false));
        TEST_ASSERT(!blind_debuff_hand(&g_bs, GAME_POKER_HAND_FLUSH, 5, g_test_planets, false));
        TEST_ASSERT(blind_debuff_hand(&g_bs, GAME_POKER_HAND_PAIR, 2, g_test_planets, false)); // repeat!
        TEST_ASSERT(g_bs.blind_state.triggered);

        init_state_for_boss(GAME_BLIND_MOUTH, 2.0f, false);
        blind_on_start(&g_bs, false, false);
        TEST_ASSERT(!blind_debuff_hand(&g_bs, GAME_POKER_HAND_TWO_PAIR, 4, g_test_planets, false));
        TEST_ASSERT(!blind_debuff_hand(&g_bs, GAME_POKER_HAND_TWO_PAIR, 4, g_test_planets, false));
        TEST_ASSERT(blind_debuff_hand(&g_bs, GAME_POKER_HAND_PAIR, 2, g_test_planets, false));
        TEST_ASSERT(g_bs.blind_state.triggered);
    }

    // ---------- 7. The Arm, The Ox, The Flint ----------
    {
        init_state_for_boss(GAME_BLIND_ARM, 2.0f, false);
        g_bs.poker_hand_level[GAME_POKER_HAND_PAIR] = 3;
        g_bs.poker_hand_base_chips[GAME_POKER_HAND_PAIR] = 40;
        g_bs.poker_hand_base_mult[GAME_POKER_HAND_PAIR] = 4;
        blind_on_start(&g_bs, false, false);
        TEST_ASSERT(!blind_debuff_hand(&g_bs, GAME_POKER_HAND_PAIR, 2, g_test_planets, false));
        TEST_ASSERT(g_bs.blind_state.triggered);
        TEST_ASSERT_EQ_INT(g_bs.poker_hand_level[GAME_POKER_HAND_PAIR], 2);
        TEST_ASSERT_EQ_INT(g_bs.poker_hand_base_chips[GAME_POKER_HAND_PAIR], 25);
        TEST_ASSERT_EQ_INT(g_bs.poker_hand_base_mult[GAME_POKER_HAND_PAIR], 3);

        // Floor at level 1
        g_bs.poker_hand_level[GAME_POKER_HAND_HIGH_CARD] = 1;
        g_bs.blind_state.triggered = false;
        TEST_ASSERT(!blind_debuff_hand(&g_bs, GAME_POKER_HAND_HIGH_CARD, 1, g_test_planets, false));
        TEST_ASSERT(!g_bs.blind_state.triggered);
        TEST_ASSERT_EQ_INT(g_bs.poker_hand_level[GAME_POKER_HAND_HIGH_CARD], 1);

        // The Ox
        init_state_for_boss(GAME_BLIND_OX, 2.0f, false);
        g_bs.stats.most_played_poker_hand = GAME_POKER_HAND_FLUSH;
        g_bs.wealth = 37;
        blind_on_start(&g_bs, false, false);
        TEST_ASSERT(!blind_debuff_hand(&g_bs, GAME_POKER_HAND_PAIR, 2, g_test_planets, false));
        TEST_ASSERT_EQ_INT(g_bs.wealth, 37);
        TEST_ASSERT(!blind_debuff_hand(&g_bs, GAME_POKER_HAND_FLUSH, 5, g_test_planets, false));
        TEST_ASSERT(g_bs.blind_state.triggered);
        TEST_ASSERT_EQ_INT(g_bs.wealth, 0);

        // The Flint (half base chips & mult, rounded half up, mult min 1)
        init_state_for_boss(GAME_BLIND_FLINT, 2.0f, false);
        blind_on_start(&g_bs, false, false);
        double chips = 35.0, mult = 1.0;
        TEST_ASSERT(blind_modify_hand(&g_bs, &chips, &mult));
        TEST_ASSERT(g_bs.blind_state.triggered);
        TEST_ASSERT_EQ_DBL(chips, 18.0, 1e-9);
        TEST_ASSERT_EQ_DBL(mult, 1.0, 1e-9);
        chips = 40.0; mult = 7.0;
        TEST_ASSERT(blind_modify_hand(&g_bs, &chips, &mult));
        TEST_ASSERT_EQ_DBL(chips, 20.0, 1e-9);
        TEST_ASSERT_EQ_DBL(mult, 4.0, 1e-9);
    }

    // ---------- 8. The Hook & The Tooth ----------
    {
        init_state_for_boss(GAME_BLIND_HOOK, 2.0f, false);
        blind_on_start(&g_bs, false, false);
        for (int i = 0; i < 5; i++) g_bs.hand.cards[i] = &g_bs.all_cards.cards[i];
        g_bs.hand.card_count = 5;
        g_bs.played_hand.cards[0] = &g_bs.all_cards.cards[10];
        g_bs.played_hand.card_count = 1;
        struct Card *out[2] = { NULL, NULL };
        int n = blind_on_press_play(&g_bs, out);
        TEST_ASSERT_EQ_INT(n, 2);
        TEST_ASSERT_EQ_INT(g_bs.hand.card_count, 3);
        TEST_ASSERT(g_bs.blind_state.triggered);
        TEST_ASSERT(g_bs.all_cards.cards[10].played_this_ante);

        init_state_for_boss(GAME_BLIND_TOOTH, 2.0f, false);
        g_bs.wealth = 3;
        blind_on_start(&g_bs, false, false);
        for (int i = 0; i < 5; i++) g_bs.played_hand.cards[i] = &g_bs.all_cards.cards[i];
        g_bs.played_hand.card_count = 5;
        blind_on_press_play(&g_bs, NULL);
        TEST_ASSERT_EQ_INT(g_bs.wealth, -2); // vanilla allows negative
        TEST_ASSERT(g_bs.blind_state.triggered);
    }

    // ---------- 9. Face-down bosses: House, Mark, Fish, Wheel ----------
    {
        init_state_for_boss(GAME_BLIND_HOUSE, 2.0f, false);
        blind_on_start(&g_bs, false, false);
        TEST_ASSERT(blind_stay_flipped(&g_bs, &g_bs.all_cards.cards[0], false, 0));
        g_bs.hands_played_in_round = 1;
        TEST_ASSERT(!blind_stay_flipped(&g_bs, &g_bs.all_cards.cards[0], false, 0));

        init_state_for_boss(GAME_BLIND_MARK, 2.0f, false);
        blind_on_start(&g_bs, false, false);
        TEST_ASSERT(!blind_stay_flipped(&g_bs, &g_bs.all_cards.cards[0], false, 0)); // 2
        TEST_ASSERT(blind_stay_flipped(&g_bs, &g_bs.all_cards.cards[9], false, 0));  // Jack
        TEST_ASSERT(blind_stay_flipped(&g_bs, &g_bs.all_cards.cards[0], true, 0));   // Pareidolia

        init_state_for_boss(GAME_BLIND_FISH, 2.0f, false);
        blind_on_start(&g_bs, false, false);
        TEST_ASSERT(!blind_stay_flipped(&g_bs, &g_bs.all_cards.cards[0], false, 0)); // initial hand face up
        blind_on_press_play(&g_bs, NULL);
        TEST_ASSERT(blind_stay_flipped(&g_bs, &g_bs.all_cards.cards[0], false, 0));  // drawn after play face down
        blind_on_drawn_to_hand(&g_bs);
        TEST_ASSERT(!blind_stay_flipped(&g_bs, &g_bs.all_cards.cards[0], false, 0)); // after discard face up

        init_state_for_boss(GAME_BLIND_WHEEL, 2.0f, false);
        blind_on_start(&g_bs, false, false);
        // 3x Oops! All 6s -> 8/7 >= 1 -> always flipped
        TEST_ASSERT(blind_stay_flipped(&g_bs, &g_bs.all_cards.cards[0], false, 3));
    }

    // ---------- 10. The Serpent ----------
    {
        init_state_for_boss(GAME_BLIND_SERPENT, 2.0f, false);
        blind_on_start(&g_bs, false, false);
        // Before play/discard: normal fill to hand size
        TEST_ASSERT_EQ_INT(blind_draw_count(&g_bs, 8), 8);
        // After play: always draw 3 even if hand has 7 cards (normally only 1)
        g_bs.hands_played_in_round = 1;
        g_bs.hand.card_count = 7;
        TEST_ASSERT_EQ_INT(blind_draw_count(&g_bs, 8), 3);
        // Even if hand has 10 cards (> hand_size 8), still draws 3
        g_bs.hand.card_count = 10;
        TEST_ASSERT_EQ_INT(blind_draw_count(&g_bs, 8), 3);
    }

    // ---------- 11. Amber Acorn, Crimson Heart, Cerulean Bell ----------
    {
        // Amber Acorn flips all jokers face down & clears on defeat/disable
        init_state_for_boss(GAME_BLIND_AMBER_ACORN, 2.0f, true);
        g_bs.jokers.joker_count = 4;
        for (int i = 0; i < 4; i++) g_bs.jokers.jokers[i].type = (uint8_t)i;
        blind_on_start(&g_bs, false, false);
        for (int i = 0; i < 4; i++) TEST_ASSERT(g_bs.jokers.jokers[i].face_down);
        blind_on_defeat(&g_bs);
        for (int i = 0; i < 4; i++) TEST_ASSERT(!g_bs.jokers.jokers[i].face_down);

        // Crimson Heart debuffs exactly 1 joker per hand and rotates to a different one
        init_state_for_boss(GAME_BLIND_CRIMSON_HEART, 2.0f, true);
        g_bs.jokers.joker_count = 3;
        blind_on_start(&g_bs, false, false);
        blind_on_drawn_to_hand(&g_bs);
        int first_deb = -1, cnt = 0;
        for (int i = 0; i < 3; i++) if (g_bs.jokers.jokers[i].debuffed) { first_deb = i; cnt++; }
        TEST_ASSERT_EQ_INT(cnt, 1);
        blind_on_press_play(&g_bs, NULL);
        TEST_ASSERT(g_bs.blind_state.triggered);
        blind_on_drawn_to_hand(&g_bs);
        int second_deb = -1; cnt = 0;
        for (int i = 0; i < 3; i++) if (g_bs.jokers.jokers[i].debuffed) { second_deb = i; cnt++; }
        TEST_ASSERT_EQ_INT(cnt, 1);
        TEST_ASSERT(second_deb != first_deb); // vanilla picks a different joker when >= 2
        blind_disable(&g_bs, false, false);
        for (int i = 0; i < 3; i++) TEST_ASSERT(!g_bs.jokers.jokers[i].debuffed);

        // Cerulean Bell forces 1 card selected in hand
        init_state_for_boss(GAME_BLIND_CERULEAN_BELL, 2.0f, true);
        blind_on_start(&g_bs, false, false);
        for (int i = 0; i < 6; i++) g_bs.hand.cards[i] = &g_bs.all_cards.cards[i];
        g_bs.hand.card_count = 6;
        blind_on_drawn_to_hand(&g_bs);
        int forced_count = 0;
        for (int i = 0; i < 6; i++)
        {
            if (g_bs.hand.cards[i]->forced_selection)
            {
                TEST_ASSERT(g_bs.hand.cards[i]->selected);
                forced_count++;
            }
        }
        TEST_ASSERT_EQ_INT(forced_count, 1);
        TEST_ASSERT_EQ_INT(g_bs.selected_cards_count, 1);
        blind_disable(&g_bs, false, false);
        for (int i = 0; i < 6; i++) TEST_ASSERT(!g_bs.hand.cards[i]->forced_selection);
    }

    if (g_test_failures == 0) printf("test_blinds: OK\n");
    return g_test_failures;
}
