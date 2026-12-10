// tests/test_stakes.c — all 8 Stakes (cumulative, v1.0.0n) & Eternal stickers.

#include "tests.h"
#include "../src/core/stakes.h"
#include "../src/core/spectral.h"
#include "../src/core/blinds.h"
#include "../src/core/rng.h"

static struct GameState st_gs;

static void st_reset(int stake)
{
    memset(&st_gs, 0, sizeof(st_gs));
    rng_set_seed("STAKES");
    st_gs.selected_stake = stake;
    st_gs.total_hands = 4;
    st_gs.total_discards = 3;
    st_gs.wealth = 20;
    st_gs.joker_slots = 5;
    st_gs.base_hand_size = 8;
    stake_apply_to_run(&st_gs);
}

int test_stakes(void)
{
    g_test_failures = 0;

    // 1. Metadata & cumulative ante scaling / Small Blind reward / discards
    for (int s = 0; s < STAKE_COUNT; s++)
    {
        TEST_ASSERT_EQ_INT(g_stake_defs[s].id, s);
        TEST_ASSERT(stake_get_def(s)->name != NULL);
    }

    // White Stake: base scaling 1, $3 Small Blind, 3 discards
    st_reset(STAKE_WHITE);
    TEST_ASSERT_EQ_INT(stake_ante_scaling_tier(STAKE_WHITE), 1);
    TEST_ASSERT_EQ_INT(st_gs.ante_score_scaling, 0);
    TEST_ASSERT_EQ_INT(stake_small_blind_reward(STAKE_WHITE), 3);
    TEST_ASSERT_EQ_INT(st_gs.total_discards, 3);

    // Red Stake: $0 Small Blind, scaling 1, 3 discards
    st_reset(STAKE_RED);
    TEST_ASSERT_EQ_INT(stake_small_blind_reward(STAKE_RED), 0);
    TEST_ASSERT_EQ_INT(stake_ante_scaling_tier(STAKE_RED), 1);
    TEST_ASSERT_EQ_INT(st_gs.total_discards, 3);

    // Green Stake: cumulative ($0 Small Blind + scaling 2)
    st_reset(STAKE_GREEN);
    TEST_ASSERT_EQ_INT(stake_small_blind_reward(STAKE_GREEN), 0);
    TEST_ASSERT_EQ_INT(stake_ante_scaling_tier(STAKE_GREEN), 2);
    TEST_ASSERT_EQ_INT(st_gs.ante_score_scaling, 1);
    TEST_ASSERT_EQ_INT(st_gs.total_discards, 3);

    // Blue Stake: cumulative ($0 Small Blind + scaling 2 + -1 discard)
    st_reset(STAKE_BLUE);
    TEST_ASSERT_EQ_INT(stake_small_blind_reward(STAKE_BLUE), 0);
    TEST_ASSERT_EQ_INT(stake_ante_scaling_tier(STAKE_BLUE), 2);
    TEST_ASSERT_EQ_INT(st_gs.total_discards, 2);

    // Purple Stake: scaling 3 + cumulative Blue/Red
    st_reset(STAKE_PURPLE);
    TEST_ASSERT_EQ_INT(stake_ante_scaling_tier(STAKE_PURPLE), 3);
    TEST_ASSERT_EQ_INT(st_gs.ante_score_scaling, 2);
    TEST_ASSERT_EQ_INT(st_gs.total_discards, 2);
    TEST_ASSERT_EQ_INT(stake_small_blind_reward(STAKE_PURPLE), 0);
    TEST_ASSERT(!stake_has_booster_ante_scaling(STAKE_PURPLE));
    TEST_ASSERT_EQ_INT(st_gs.base_hand_size, 8);

    // Orange Stake (1.0.1f): Perishable stickers, no booster-price scaling
    st_reset(STAKE_ORANGE);
    TEST_ASSERT(!stake_has_booster_ante_scaling(STAKE_ORANGE));
    TEST_ASSERT_EQ_INT(stake_booster_buy_price(4, 0, STAKE_PURPLE, 4), 4);
    TEST_ASSERT_EQ_INT(stake_booster_buy_price(4, 0, STAKE_ORANGE, 1), 4);
    TEST_ASSERT_EQ_INT(stake_booster_buy_price(4, 0, STAKE_ORANGE, 2), 4);
    TEST_ASSERT_EQ_INT(stake_booster_buy_price(4, 0, STAKE_ORANGE, 4), 4);
    TEST_ASSERT_EQ_INT(stake_booster_buy_price(8, 50, STAKE_ORANGE, 4), 4);
    TEST_ASSERT_EQ_INT(st_gs.base_hand_size, 8);
    TEST_ASSERT(strstr(stake_get_def(STAKE_ORANGE)->description, "Perishable") != NULL);

    // Gold Stake (1.0.1f): Rental stickers, hand size unchanged, cumulative Orange/Purple/Blue/Black/Green/Red
    st_reset(STAKE_GOLD);
    TEST_ASSERT_EQ_INT(st_gs.base_hand_size, 8);
    TEST_ASSERT_EQ_INT(st_gs.total_discards, 2);
    TEST_ASSERT_EQ_INT(st_gs.ante_score_scaling, 2);
    TEST_ASSERT_EQ_INT(stake_small_blind_reward(STAKE_GOLD), 0);
    TEST_ASSERT(!stake_has_booster_ante_scaling(STAKE_GOLD));
    TEST_ASSERT_EQ_INT(stake_booster_buy_price(6, 0, STAKE_GOLD, 3), 6);
    TEST_ASSERT(strstr(stake_get_def(STAKE_GOLD)->description, "Rental") != NULL);

    // 2. Sticker compatibility
    TEST_ASSERT(!stake_joker_eternal_compat(JOKER_TYPE_GROS_MICHEL));
    TEST_ASSERT(!stake_joker_eternal_compat(JOKER_TYPE_MR_BONES));
    TEST_ASSERT(!stake_joker_eternal_compat(JOKER_TYPE_LUCHADOR));
    TEST_ASSERT(!stake_joker_eternal_compat(JOKER_TYPE_DIET_COLA));
    TEST_ASSERT(!stake_joker_eternal_compat(JOKER_TYPE_INVISIBLE_JOKER));
    TEST_ASSERT(stake_joker_eternal_compat(JOKER_TYPE_JOKER));
    TEST_ASSERT(stake_joker_eternal_compat(JOKER_TYPE_BLUEPRINT));

    TEST_ASSERT(!stake_joker_perishable_compat(JOKER_TYPE_GREEN_JOKER));
    TEST_ASSERT(!stake_joker_perishable_compat(JOKER_TYPE_VAMPIRE));
    TEST_ASSERT(!stake_joker_perishable_compat(JOKER_TYPE_RIDE_THE_BUS));
    TEST_ASSERT(!stake_joker_perishable_compat(JOKER_TYPE_MADNESS));
    TEST_ASSERT(stake_joker_perishable_compat(JOKER_TYPE_JOKER));
    TEST_ASSERT(stake_joker_perishable_compat(JOKER_TYPE_BLUEPRINT));

    // 3. Sticker spawn probabilities across stakes
    {
        // White/Red/Green: zero stickers
        st_reset(STAKE_GREEN);
        for (int i = 0; i < 200; i++)
        {
            struct Joker j;
            memset(&j, 0, sizeof(j));
            j.type = JOKER_TYPE_JOKER;
            stake_roll_joker_stickers(&st_gs, &j);
            TEST_ASSERT(!j.eternal && !j.perishable && !j.rental);
        }

        // Black Stake: ~30% Eternal, 0% Perishable, 0% Rental
        st_reset(STAKE_BLACK);
        int et = 0, pe = 0, re = 0;
        for (int i = 0; i < 4000; i++)
        {
            struct Joker j;
            memset(&j, 0, sizeof(j));
            j.type = JOKER_TYPE_JOKER;
            stake_roll_joker_stickers(&st_gs, &j);
            if (j.eternal) et++;
            if (j.perishable) pe++;
            if (j.rental) re++;
        }
        TEST_ASSERT_EQ_DBL(et / 4000.0, 0.30, 0.03);
        TEST_ASSERT_EQ_INT(pe, 0);
        TEST_ASSERT_EQ_INT(re, 0);

        // Orange Stake (Update 1.0.1f): ~30% Eternal, ~30% Perishable, 0% Rental
        st_reset(STAKE_ORANGE);
        et = pe = re = 0;
        for (int i = 0; i < 4000; i++)
        {
            struct Joker j;
            memset(&j, 0, sizeof(j));
            j.type = JOKER_TYPE_JOKER;
            stake_roll_joker_stickers(&st_gs, &j);
            if (j.eternal) et++;
            if (j.perishable) pe++;
            if (j.rental) re++;
        }
        TEST_ASSERT_EQ_DBL(et / 4000.0, 0.30, 0.03);
        TEST_ASSERT_EQ_DBL(pe / 4000.0, 0.30, 0.03); // Update 1.0.1f: 30% Perishable
        TEST_ASSERT_EQ_INT(re, 0);

        // Gold Stake (Update 1.0.1f): ~30% Eternal, ~30% Perishable, ~30% Rental
        st_reset(STAKE_GOLD);
        et = pe = re = 0;
        for (int i = 0; i < 5000; i++)
        {
            struct Joker j;
            memset(&j, 0, sizeof(j));
            j.type = JOKER_TYPE_JOKER;
            stake_roll_joker_stickers(&st_gs, &j);
            if (j.eternal) et++;
            if (j.perishable) pe++;
            if (j.rental) re++;
        }
        TEST_ASSERT_EQ_DBL(et / 5000.0, 0.30, 0.03);
        TEST_ASSERT_EQ_DBL(pe / 5000.0, 0.30, 0.03); // Update 1.0.1f
        TEST_ASSERT_EQ_DBL(re / 5000.0, 0.30, 0.03); // Update 1.0.1f: 30% Rental

        // Incompatible jokers never get Eternal / Perishable
        for (int i = 0; i < 500; i++)
        {
            struct Joker g;
            memset(&g, 0, sizeof(g));
            g.type = JOKER_TYPE_GROS_MICHEL;
            stake_roll_joker_stickers(&st_gs, &g);
            TEST_ASSERT(!g.eternal);

            struct Joker m;
            memset(&m, 0, sizeof(m));
            m.type = JOKER_TYPE_GREEN_JOKER;
            stake_roll_joker_stickers(&st_gs, &m);
            TEST_ASSERT(!m.perishable);
        }
    }

    // 4. Eternal blocks sell, Ankh, Hex, Madness
    {
        struct Joker j;
        memset(&j, 0, sizeof(j));
        j.type = JOKER_TYPE_JOKER;
        j.eternal = true;
        TEST_ASSERT(!stake_joker_can_sell(&j));
        TEST_ASSERT(!stake_joker_can_destroy(&j));
        j.eternal = false;
        TEST_ASSERT(stake_joker_can_sell(&j));
        TEST_ASSERT(stake_joker_can_destroy(&j));

        // Hex preserves Eternal jokers while destroying non-Eternal ones
        st_reset(STAKE_BLACK);
        st_gs.jokers.joker_count = 3;
        st_gs.jokers.jokers[0].type = JOKER_TYPE_JOKER;
        st_gs.jokers.jokers[0].edition = CARD_EDITION_FOIL;
        st_gs.jokers.jokers[0].eternal = true;
        st_gs.jokers.jokers[1].type = JOKER_TYPE_GREEDY_JOKER;
        st_gs.jokers.jokers[1].edition = CARD_EDITION_BASE; // only editionless -> gets Polychrome
        st_gs.jokers.jokers[2].type = JOKER_TYPE_LUSTY_JOKER;
        st_gs.jokers.jokers[2].edition = CARD_EDITION_HOLOGRAPHIC;
        st_gs.jokers.jokers[2].eternal = false;

        struct SpectralResult sres;
        spectral_use(&st_gs, SPECTRAL_TYPE_HEX, &sres);
        TEST_ASSERT_EQ_INT(st_gs.jokers.joker_count, 2);
        TEST_ASSERT_EQ_INT(st_gs.jokers.jokers[0].type, JOKER_TYPE_JOKER);
        TEST_ASSERT(st_gs.jokers.jokers[0].eternal);
        TEST_ASSERT_EQ_INT(st_gs.jokers.jokers[1].type, JOKER_TYPE_GREEDY_JOKER);
        TEST_ASSERT_EQ_INT(st_gs.jokers.jokers[1].edition, CARD_EDITION_POLYCHROME);

        // Ankh preserves Eternal jokers and creates a copy of chosen joker
        st_reset(STAKE_BLACK);
        st_gs.jokers.joker_count = 3;
        st_gs.jokers.jokers[0].type = JOKER_TYPE_JOKER;
        st_gs.jokers.jokers[0].eternal = true;
        st_gs.jokers.jokers[1].type = JOKER_TYPE_MIME;
        st_gs.jokers.jokers[1].eternal = true;
        st_gs.jokers.jokers[2].type = JOKER_TYPE_BANNER;
        st_gs.jokers.jokers[2].eternal = false;
        spectral_use(&st_gs, SPECTRAL_TYPE_ANKH, &sres);
        // Both eternals survived + copy of whichever was chosen (3 or 4 total depending on whether Banner was chosen)
        int eternal_found = 0;
        for (int i = 0; i < st_gs.jokers.joker_count; i++)
        {
            if (st_gs.jokers.jokers[i].eternal) eternal_found++;
        }
        TEST_ASSERT(eternal_found >= 2);

        // Madness: gains +X0.5 Mult on Small/Big Blind, ignores Boss Blind, never destroys Eternal
        st_reset(STAKE_BLACK);
        st_gs.jokers.joker_count = 3;
        st_gs.jokers.jokers[0].type = JOKER_TYPE_MADNESS;
        st_gs.jokers.jokers[0].param1 = 100;
        st_gs.jokers.jokers[1].type = JOKER_TYPE_BLUEPRINT;
        st_gs.jokers.jokers[1].eternal = true;
        st_gs.jokers.jokers[2].type = JOKER_TYPE_JOKER;
        st_gs.jokers.jokers[2].eternal = false;

        // Boss blind -> does nothing
        TEST_ASSERT_EQ_INT(stake_madness_on_select_blind(&st_gs, 0, true), -1);
        TEST_ASSERT_EQ_INT(st_gs.jokers.jokers[0].param1, 100);
        TEST_ASSERT_EQ_INT(st_gs.jokers.joker_count, 3);

        // Small blind -> +50 (+X0.5), destroys non-Eternal Joker [2]
        int destroyed = stake_madness_on_select_blind(&st_gs, 0, false);
        TEST_ASSERT_EQ_INT(destroyed, 2);
        TEST_ASSERT_EQ_INT(st_gs.jokers.jokers[0].param1, 150);
        TEST_ASSERT_EQ_INT(st_gs.jokers.joker_count, 2);
        TEST_ASSERT_EQ_INT(st_gs.jokers.jokers[1].type, JOKER_TYPE_BLUEPRINT);

        // Next Small blind: only Eternal left -> still scales +X0.5, destroys nothing
        destroyed = stake_madness_on_select_blind(&st_gs, 0, false);
        TEST_ASSERT_EQ_INT(destroyed, -1);
        TEST_ASSERT_EQ_INT(st_gs.jokers.jokers[0].param1, 200);
        TEST_ASSERT_EQ_INT(st_gs.jokers.joker_count, 2);
    }

    // 5. Perishable: 5-round countdown, debuffed at 0, stays debuffed across blind start/defeat
    {
        st_reset(STAKE_ORANGE);
        st_gs.jokers.joker_count = 1;
        st_gs.jokers.jokers[0].type = JOKER_TYPE_JOKER;
        st_gs.jokers.jokers[0].perishable = true;
        st_gs.jokers.jokers[0].perish_tally = STAKE_PERISHABLE_ROUNDS;
        st_gs.jokers.jokers[0].debuffed = false;

        for (int r = 1; r <= 4; r++)
        {
            stake_end_of_round_jokers(&st_gs);
            TEST_ASSERT_EQ_INT(st_gs.jokers.jokers[0].perish_tally, 5 - r);
            TEST_ASSERT(!st_gs.jokers.jokers[0].debuffed);
            TEST_ASSERT(!stake_joker_is_perished(&st_gs.jokers.jokers[0]));
        }

        // 5th round -> perished & debuffed
        stake_end_of_round_jokers(&st_gs);
        TEST_ASSERT_EQ_INT(st_gs.jokers.jokers[0].perish_tally, 0);
        TEST_ASSERT(st_gs.jokers.jokers[0].debuffed);
        TEST_ASSERT(stake_joker_is_perished(&st_gs.jokers.jokers[0]));

        // Blind start / defeat must NOT clear a perished joker's debuff
        blind_on_defeat(&st_gs);
        TEST_ASSERT(st_gs.jokers.jokers[0].debuffed);
        blind_on_start(&st_gs, false, false);
        TEST_ASSERT(st_gs.jokers.jokers[0].debuffed);
    }

    // 6. Rental: $1 buy, $1 + sell_bonus sell, -$3 end of round
    {
        st_reset(STAKE_GOLD);
        st_gs.wealth = 10;
        st_gs.jokers.joker_count = 2;

        struct Joker *r1 = &st_gs.jokers.jokers[0];
        r1->type = JOKER_TYPE_BLUEPRINT;
        r1->value = 10;
        r1->edition = CARD_EDITION_POLYCHROME;
        r1->rental = true;
        r1->sell_bonus = 0;

        TEST_ASSERT_EQ_INT(stake_joker_buy_price(r1, 0), 1);
        TEST_ASSERT_EQ_INT(stake_joker_sell_price(r1, 0), 1);
        r1->sell_bonus = 3;
        TEST_ASSERT_EQ_INT(stake_joker_sell_price(r1, 0), 4);

        struct Joker *r2 = &st_gs.jokers.jokers[1];
        r2->type = JOKER_TYPE_JOKER;
        r2->value = 2;
        r2->rental = true;

        int fee = stake_end_of_round_jokers(&st_gs);
        TEST_ASSERT_EQ_INT(fee, 6);
        TEST_ASSERT_EQ_INT(st_gs.wealth, 4);
    }

    // 7. Endless curve (antes 1-8 table, 9+ formula, 2 significant digits)
    {
        static const double expected[3][7] = {
            {110000.0, 560000.0, 7200000.0, 300000000.0, 47000000000.0, 29000000000000.0, 77000000000000000.0},
            {230000.0, 1100000.0, 14000000.0, 600000000.0, 94000000000.0, 58000000000000.0, 150000000000000000.0},
            {460000.0, 2200000.0, 29000000.0, 1200000000.0, 180000000000.0, 110000000000000.0, 300000000000000000.0},
        };
        for (int s = 0; s < 3; s++)
        {
            for (int a = 9; a <= 15; a++)
            {
                TEST_ASSERT_EQ_DBL(stake_ante_base_score(s, a), expected[s][a - 9], 0.5);
            }
        }
        TEST_ASSERT_EQ_DBL(stake_ante_base_score(0, 0), 100.0, 0.0);
        TEST_ASSERT_EQ_DBL(stake_ante_base_score(0, -2), 100.0, 0.0);
        TEST_ASSERT_EQ_DBL(stake_ante_base_score(0, 1), 300.0, 0.0);
        TEST_ASSERT_EQ_DBL(stake_ante_base_score(0, 8), 50000.0, 0.0);
        TEST_ASSERT_EQ_DBL(stake_ante_base_score(1, 2), 900.0, 0.0);    // 1.0.1f scaling 2: 300, 900, 2600, 8000, 20000, 36000, 60000, 100000
        TEST_ASSERT_EQ_DBL(stake_ante_base_score(2, 8), 200000.0, 0.0);
        TEST_ASSERT_EQ_DBL(stake_ante_base_score(0, 3), 2000.0, 0.0);   // 1.0.1f scaling 1 ante 3-4: 2000, 5000
        TEST_ASSERT_EQ_DBL(stake_ante_base_score(0, 4), 5000.0, 0.0);
        TEST_ASSERT_EQ_DBL(stake_ante_base_score(1, 8), 100000.0, 0.0);
        TEST_ASSERT(stake_ante_base_score(0, 16) > stake_ante_base_score(0, 15));
    }

    // 8. You Win panel only on the first ante 8 boss; Endless Mode suppresses it
    {
        st_reset(STAKE_WHITE);
        st_gs.ante = 8;
        st_gs.blind = GAME_BLIND_LARGE;
        TEST_ASSERT(!stake_is_win_round(&st_gs));
        st_gs.blind = GAME_BLIND_LARGE + 1;
        TEST_ASSERT(stake_is_win_round(&st_gs));
        st_gs.ante = 7;
        TEST_ASSERT(!stake_is_win_round(&st_gs));
        st_gs.ante = 8;
        stake_begin_endless(&st_gs);
        TEST_ASSERT(!stake_is_win_round(&st_gs));
    }

    if (g_test_failures == 0) printf("test_stakes: OK\n");
    return g_test_failures;
}
