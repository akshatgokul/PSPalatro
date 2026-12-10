// tests/test_vouchers.c — all 32 vanilla Balatro Vouchers, pool unlocking,
// shop persistence, extra vouchers, and every voucher effect.

#include "tests.h"
#include "../src/core/vouchers.h"
#include "../src/core/rng.h"
#include "../src/core/shop.h"
#include "../src/core/cashout.h"

static struct GameState s_state;

static void reset_state(const char *seed)
{
    memset(&s_state, 0, sizeof(s_state));
    rng_set_seed(seed);
    s_state.ante = 1;
    s_state.wealth = 100;
    s_state.total_hands = 4;
    s_state.total_discards = 3;
    s_state.base_hand_size = 8;
    s_state.joker_slots = 5;
    s_state.consumable_slots = 2;
    s_state.shop.total_items = 2;
    s_state.shop.total_boosters = 2;
    s_state.shop.reroll_cost = 5;
    s_state.stage = GAME_STAGE_SHOP;
    voucher_init_run(&s_state);
}

static void init_dummy_blinds(struct BlindType blinds[GAME_BLIND_TYPE_COUNT])
{
    memset(blinds, 0, sizeof(struct BlindType) * GAME_BLIND_TYPE_COUNT);
    for (int i = 0; i < GAME_BLIND_TYPE_COUNT; i++)
    {
        blinds[i].type = i;
        blinds[i].boss = (i >= 2);
        blinds[i].showdown = (i == GAME_BLIND_CERULEAN_BELL || i == GAME_BLIND_VERDANT_LEAF ||
                              i == GAME_BLIND_VIOLET_VESSEL || i == GAME_BLIND_AMBER_ACORN ||
                              i == GAME_BLIND_CRIMSON_HEART);
        blinds[i].min = blinds[i].showdown ? 8 : 1;
        blinds[i].max = 10;
        blinds[i].mult = 2.0f;
    }
    blinds[GAME_BLIND_SMALL].boss = false;
    blinds[GAME_BLIND_LARGE].boss = false;
}

int test_vouchers(void)
{
    g_test_failures = 0;

    // ---------- Table integrity: 32 vouchers, 16 Tier-1 + 16 Tier-2 ----------
    {
        int t1 = 0, t2 = 0;
        for (int i = 0; i < VOUCHER_TYPE_COUNT; i++)
        {
            TEST_ASSERT_EQ_INT(g_voucher_defs[i].type, i);
            TEST_ASSERT(g_voucher_defs[i].name != NULL);
            TEST_ASSERT_EQ_INT(g_voucher_defs[i].cost, 10);
            if (g_voucher_defs[i].tier == 1)
            {
                t1++;
                TEST_ASSERT_EQ_INT(g_voucher_defs[i].prereq, -1);
            }
            else
            {
                t2++;
                TEST_ASSERT_EQ_INT(g_voucher_defs[i].tier, 2);
                TEST_ASSERT(g_voucher_defs[i].prereq >= 0 && g_voucher_defs[i].prereq < VOUCHER_TYPE_COUNT);
                TEST_ASSERT_EQ_INT(g_voucher_defs[g_voucher_defs[i].prereq].tier, 1);
            }
        }
        TEST_ASSERT_EQ_INT(t1, 16);
        TEST_ASSERT_EQ_INT(t2, 16);
    }

    // ---------- Tier-2 unlocking & pool exhaustion ----------
    {
        reset_state("VPOOL");
        // Initially only Tier-1 can appear
        for (int i = 0; i < VOUCHER_TYPE_COUNT; i++)
        {
            TEST_ASSERT_EQ_INT(voucher_can_appear(&s_state, i), g_voucher_defs[i].tier == 1);
        }
        // Picking never returns a Tier-2 voucher before its Tier-1 is owned
        for (int k = 0; k < 50; k++)
        {
            int picked = voucher_pick_next(&s_state, NULL, 0);
            TEST_ASSERT(picked >= 0 && g_voucher_defs[picked].tier == 1);
        }
        // Redeeming Tier-1 unlocks its Tier-2 and removes Tier-1
        TEST_ASSERT(voucher_redeem(&s_state, VOUCHER_OVERSTOCK));
        TEST_ASSERT(!voucher_can_appear(&s_state, VOUCHER_OVERSTOCK));
        TEST_ASSERT(voucher_can_appear(&s_state, VOUCHER_OVERSTOCK_PLUS));
        // Double redeem fails
        TEST_ASSERT(!voucher_redeem(&s_state, VOUCHER_OVERSTOCK));

        // Exhaust all 32 vouchers -> returns -1
        for (int i = 0; i < VOUCHER_TYPE_COUNT; i++)
        {
            if (g_voucher_defs[i].tier == 1 && !voucher_is_owned(&s_state, i))
            {
                TEST_ASSERT(voucher_redeem(&s_state, i));
            }
        }
        for (int i = 0; i < VOUCHER_TYPE_COUNT; i++)
        {
            if (g_voucher_defs[i].tier == 2)
            {
                TEST_ASSERT(voucher_can_appear(&s_state, i));
                TEST_ASSERT(voucher_redeem(&s_state, i));
            }
        }
        TEST_ASSERT_EQ_INT(voucher_pick_next(&s_state, NULL, 0), -1);
    }

    // ---------- Shop voucher persistence across shops & rerolls, new ante roll, extra vouchers ----------
    {
        reset_state("VPERSIST");
        int ante1_v = s_state.current_ante_voucher;
        TEST_ASSERT(ante1_v >= 0 && g_voucher_defs[ante1_v].tier == 1);

        voucher_shop_enter(&s_state);
        TEST_ASSERT_EQ_INT(s_state.shop.voucher_count, 1);
        TEST_ASSERT_EQ_INT(s_state.shop.vouchers[0].type, ante1_v);

        // Entering shop again in same ante without buying preserves the exact same voucher
        voucher_shop_enter(&s_state);
        TEST_ASSERT_EQ_INT(s_state.shop.voucher_count, 1);
        TEST_ASSERT_EQ_INT(s_state.shop.vouchers[0].type, ante1_v);

        // Voucher Tag adds an extra distinct voucher slot
        int extra_slot = voucher_add_extra_to_shop(&s_state);
        TEST_ASSERT_EQ_INT(extra_slot, 1);
        TEST_ASSERT_EQ_INT(s_state.shop.voucher_count, 2);
        TEST_ASSERT(s_state.shop.vouchers[1].type != ante1_v);

        // Buying slot 0 deducts $10, marks owned, clears current_ante_voucher
        int before_wealth = s_state.wealth;
        TEST_ASSERT(voucher_buy_from_shop(&s_state, 0, false));
        TEST_ASSERT_EQ_INT(s_state.wealth, before_wealth - 10);
        TEST_ASSERT(voucher_is_owned(&s_state, ante1_v));
        TEST_ASSERT_EQ_INT(s_state.current_ante_voucher, -1);
        TEST_ASSERT_EQ_INT(s_state.shop.voucher_count, 1);

        // Next shop in same ante has 0 vouchers until ante changes
        voucher_shop_enter(&s_state);
        TEST_ASSERT_EQ_INT(s_state.shop.voucher_count, 0);

        // New ante rolls a fresh voucher
        voucher_on_new_ante(&s_state);
        TEST_ASSERT(s_state.current_ante_voucher >= 0);
        TEST_ASSERT(s_state.current_ante_voucher != ante1_v);
        voucher_shop_enter(&s_state);
        TEST_ASSERT_EQ_INT(s_state.shop.voucher_count, 1);
    }

    // ---------- Credit Card debt allowance for voucher purchase ----------
    {
        reset_state("VCREDIT");
        voucher_shop_enter(&s_state);
        s_state.wealth = 5;
        TEST_ASSERT(!voucher_buy_from_shop(&s_state, 0, false));
        TEST_ASSERT(voucher_buy_from_shop(&s_state, 0, true));
        TEST_ASSERT_EQ_INT(s_state.wealth, -5);
    }

    // ---------- Overstock / Overstock Plus ----------
    {
        reset_state("VOVER");
        TEST_ASSERT_EQ_INT(s_state.shop.total_items, 2);
        voucher_redeem(&s_state, VOUCHER_OVERSTOCK);
        TEST_ASSERT_EQ_INT(s_state.shop.total_items, 3);
        voucher_redeem(&s_state, VOUCHER_OVERSTOCK_PLUS);
        TEST_ASSERT_EQ_INT(s_state.shop.total_items, 4);
    }

    // ---------- Clearance Sale / Liquidation ----------
    {
        reset_state("VDISC");
        TEST_ASSERT_EQ_INT(voucher_discount_percent(&s_state), 0);
        TEST_ASSERT_EQ_INT(voucher_buy_price(&s_state), 10);

        voucher_redeem(&s_state, VOUCHER_CLEARANCE_SALE);
        TEST_ASSERT_EQ_INT(voucher_discount_percent(&s_state), 25);
        TEST_ASSERT_EQ_INT(voucher_buy_price(&s_state), 7);
        TEST_ASSERT_EQ_INT(shop_joker_buy_price(4, CARD_EDITION_BASE, voucher_discount_percent(&s_state)), 3);

        voucher_redeem(&s_state, VOUCHER_LIQUIDATION);
        TEST_ASSERT_EQ_INT(voucher_discount_percent(&s_state), 50);
        TEST_ASSERT_EQ_INT(voucher_buy_price(&s_state), 5);
        TEST_ASSERT_EQ_INT(shop_joker_buy_price(4, CARD_EDITION_BASE, voucher_discount_percent(&s_state)), 2);
    }

    // ---------- Hone / Glow Up ----------
    {
        reset_state("VHONE");
        TEST_ASSERT_EQ_INT(voucher_edition_rate(&s_state), 1);
        int base_hits = 0, hone_hits = 0, glow_hits = 0;

        for (int i = 0; i < 4000; i++)
        {
            int e = voucher_poll_joker_edition(&s_state);
            if (e == CARD_EDITION_FOIL || e == CARD_EDITION_HOLOGRAPHIC || e == CARD_EDITION_POLYCHROME) base_hits++;
        }

        voucher_redeem(&s_state, VOUCHER_HONE);
        TEST_ASSERT_EQ_INT(voucher_edition_rate(&s_state), 2);
        for (int i = 0; i < 4000; i++)
        {
            int e = voucher_poll_joker_edition(&s_state);
            if (e == CARD_EDITION_FOIL || e == CARD_EDITION_HOLOGRAPHIC || e == CARD_EDITION_POLYCHROME) hone_hits++;
        }

        voucher_redeem(&s_state, VOUCHER_GLOW_UP);
        TEST_ASSERT_EQ_INT(voucher_edition_rate(&s_state), 4);
        for (int i = 0; i < 4000; i++)
        {
            int e = voucher_poll_joker_edition(&s_state);
            if (e == CARD_EDITION_FOIL || e == CARD_EDITION_HOLOGRAPHIC || e == CARD_EDITION_POLYCHROME) glow_hits++;
        }

        TEST_ASSERT(hone_hits > base_hits);
        TEST_ASSERT(glow_hits > hone_hits);
    }

    // ---------- Reroll Surplus / Reroll Glut ----------
    {
        reset_state("VREROLL");
        TEST_ASSERT_EQ_INT(s_state.shop.reroll_cost, 5);
        voucher_redeem(&s_state, VOUCHER_REROLL_SURPLUS);
        TEST_ASSERT_EQ_INT(s_state.shop.reroll_cost, 3);
        voucher_redeem(&s_state, VOUCHER_REROLL_GLUT);
        TEST_ASSERT_EQ_INT(s_state.shop.reroll_cost, 1);
    }

    // ---------- Crystal Ball / Omen Globe ----------
    {
        reset_state("VOMEN");
        TEST_ASSERT_EQ_INT(s_state.consumable_slots, 2);
        TEST_ASSERT(!voucher_omen_globe_roll(&s_state));
        voucher_redeem(&s_state, VOUCHER_CRYSTAL_BALL);
        TEST_ASSERT_EQ_INT(s_state.consumable_slots, 3);

        voucher_redeem(&s_state, VOUCHER_OMEN_GLOBE);
        int hits = 0;
        for (int i = 0; i < 2000; i++)
        {
            if (voucher_omen_globe_roll(&s_state)) hits++;
        }
        // ~20% of 2000 = 400
        TEST_ASSERT(hits > 300 && hits < 500);
    }

    // ---------- Telescope / Observatory ----------
    {
        reset_state("VTELE");
        TEST_ASSERT_EQ_INT(voucher_telescope_planet(&s_state), -1);
        voucher_redeem(&s_state, VOUCHER_TELESCOPE);
        // No hands played yet -> -1
        TEST_ASSERT_EQ_INT(voucher_telescope_planet(&s_state), -1);

        // Tie between Pair (3) and Flush (3) -> higher hand Flush (Jupiter) wins
        s_state.stats.poker_hands_played[GAME_POKER_HAND_PAIR] = 3;
        s_state.stats.poker_hands_played[GAME_POKER_HAND_FLUSH] = 3;
        TEST_ASSERT_EQ_INT(voucher_telescope_planet(&s_state), PLANET_TYPE_JUPITER);

        // Pair strictly more played (5) -> Mercury wins
        s_state.stats.poker_hands_played[GAME_POKER_HAND_PAIR] = 5;
        TEST_ASSERT_EQ_INT(voucher_telescope_planet(&s_state), PLANET_TYPE_MERCURY);

        // Observatory: held Mercury matches Pair, does not match Flush
        s_state.consumables.item_count = 2;
        s_state.consumables.items[0].type = ITEM_TYPE_PLANET;
        s_state.consumables.items[0].planet.type = PLANET_TYPE_MERCURY;
        s_state.consumables.items[1].type = ITEM_TYPE_TAROT;
        s_state.consumables.items[1].tarot.type = TAROT_TYPE_FOOL;

        TEST_ASSERT(!voucher_observatory_matches(&s_state, 0, GAME_POKER_HAND_PAIR));
        voucher_redeem(&s_state, VOUCHER_OBSERVATORY);
        TEST_ASSERT(voucher_observatory_matches(&s_state, 0, GAME_POKER_HAND_PAIR));
        TEST_ASSERT(!voucher_observatory_matches(&s_state, 0, GAME_POKER_HAND_FLUSH));
        TEST_ASSERT(!voucher_observatory_matches(&s_state, 1, GAME_POKER_HAND_PAIR));
    }

    // ---------- Grabber / Nacho Tong / Wasteful / Recyclomancy ----------
    {
        reset_state("VHANDS");
        voucher_redeem(&s_state, VOUCHER_GRABBER);
        TEST_ASSERT_EQ_INT(s_state.total_hands, 5);
        voucher_redeem(&s_state, VOUCHER_NACHO_TONG);
        TEST_ASSERT_EQ_INT(s_state.total_hands, 6);

        voucher_redeem(&s_state, VOUCHER_WASTEFUL);
        TEST_ASSERT_EQ_INT(s_state.total_discards, 4);
        voucher_redeem(&s_state, VOUCHER_RECYCLOMANCY);
        TEST_ASSERT_EQ_INT(s_state.total_discards, 5);
    }

    // ---------- Tarot & Planet Merchant / Tycoon ----------
    {
        reset_state("VMERCH");
        TEST_ASSERT_EQ_DBL(voucher_tarot_rate(&s_state), 4.0, 0.001);
        TEST_ASSERT_EQ_DBL(voucher_planet_rate(&s_state), 4.0, 0.001);

        voucher_redeem(&s_state, VOUCHER_TAROT_MERCHANT);
        TEST_ASSERT_EQ_DBL(voucher_tarot_rate(&s_state), 9.6, 0.001);
        voucher_redeem(&s_state, VOUCHER_TAROT_TYCOON);
        TEST_ASSERT_EQ_DBL(voucher_tarot_rate(&s_state), 32.0, 0.001);

        voucher_redeem(&s_state, VOUCHER_PLANET_MERCHANT);
        TEST_ASSERT_EQ_DBL(voucher_planet_rate(&s_state), 9.6, 0.001);
        voucher_redeem(&s_state, VOUCHER_PLANET_TYCOON);
        TEST_ASSERT_EQ_DBL(voucher_planet_rate(&s_state), 32.0, 0.001);

        // Weighted shop rolls should strongly favor tarots/planets now (32 each vs 20 joker)
        int tarots = 0, planets = 0, jokers = 0;
        for (int i = 0; i < 2000; i++)
        {
            enum ItemType t = voucher_roll_shop_item_type(&s_state, 0.0);
            if (t == ITEM_TYPE_TAROT) tarots++;
            else if (t == ITEM_TYPE_PLANET) planets++;
            else if (t == ITEM_TYPE_JOKER) jokers++;
        }
        TEST_ASSERT(tarots > jokers);
        TEST_ASSERT(planets > jokers);
    }

    // ---------- Seed Money / Money Tree ----------
    {
        reset_state("VINT");
        TEST_ASSERT_EQ_INT(voucher_interest_cap(&s_state), 25);
        TEST_ASSERT_EQ_INT(cashout_interest(200, 1, voucher_interest_cap(&s_state)), 5);

        voucher_redeem(&s_state, VOUCHER_SEED_MONEY);
        TEST_ASSERT_EQ_INT(voucher_interest_cap(&s_state), 50);
        TEST_ASSERT_EQ_INT(cashout_interest(200, 1, voucher_interest_cap(&s_state)), 10);

        voucher_redeem(&s_state, VOUCHER_MONEY_TREE);
        TEST_ASSERT_EQ_INT(voucher_interest_cap(&s_state), 100);
        TEST_ASSERT_EQ_INT(cashout_interest(200, 1, voucher_interest_cap(&s_state)), 20);
    }

    // ---------- Blank / Antimatter ----------
    {
        reset_state("VBLANK");
        TEST_ASSERT_EQ_INT(s_state.joker_slots, 5);
        voucher_redeem(&s_state, VOUCHER_BLANK);
        TEST_ASSERT_EQ_INT(s_state.joker_slots, 5);
        TEST_ASSERT(voucher_can_appear(&s_state, VOUCHER_ANTIMATTER));
        voucher_redeem(&s_state, VOUCHER_ANTIMATTER);
        TEST_ASSERT_EQ_INT(s_state.joker_slots, 6);
    }

    // ---------- Magic Trick / Illusion ----------
    {
        reset_state("VMAGIC");
        TEST_ASSERT_EQ_DBL(voucher_playing_card_rate(&s_state), 0.0, 0.001);
        for (int i = 0; i < 200; i++)
        {
            TEST_ASSERT(voucher_roll_shop_item_type(&s_state, 0.0) != ITEM_TYPE_CARD);
        }

        voucher_redeem(&s_state, VOUCHER_MAGIC_TRICK);
        TEST_ASSERT_EQ_DBL(voucher_playing_card_rate(&s_state), 4.0, 0.001);
        int cards_seen = 0;
        for (int i = 0; i < 500; i++)
        {
            if (voucher_roll_shop_item_type(&s_state, 0.0) == ITEM_TYPE_CARD) cards_seen++;
        }
        TEST_ASSERT(cards_seen > 20);

        // Illusion rolls enhancements, editions, and seals
        voucher_redeem(&s_state, VOUCHER_ILLUSION);
        int enh = 0, ed = 0, seal = 0;
        for (int i = 0; i < 500; i++)
        {
            struct Card c;
            memset(&c, 0, sizeof(c));
            voucher_illusion_roll_card(&s_state, &c);
            if (c.enhancement != CARD_ENHANCEMENT_NONE) enh++;
            if (c.edition != CARD_EDITION_BASE) ed++;
            if (c.seal != CARD_SEAL_NONE) seal++;
        }
        TEST_ASSERT(enh > 120 && enh < 280);
        TEST_ASSERT(ed > 50 && ed < 160);
        TEST_ASSERT(seal > 50 && seal < 160);

        // Shop playing card pricing
        struct Card foil_card;
        memset(&foil_card, 0, sizeof(foil_card));
        foil_card.edition = CARD_EDITION_FOIL;
        TEST_ASSERT_EQ_INT(voucher_shop_card_buy_price(&s_state, &foil_card), 3); // $1 + $2 Foil
    }

    // ---------- Hieroglyph / Petroglyph ----------
    {
        reset_state("VHIERO");
        s_state.ante = 2;
        voucher_redeem(&s_state, VOUCHER_HIEROGLYPH);
        TEST_ASSERT_EQ_INT(s_state.ante, 1);
        TEST_ASSERT_EQ_INT(s_state.total_hands, 3);

        voucher_redeem(&s_state, VOUCHER_PETROGLYPH);
        TEST_ASSERT_EQ_INT(s_state.ante, 0);
        TEST_ASSERT_EQ_INT(s_state.total_discards, 2);
    }

    // ---------- Director's Cut / Retcon ----------
    {
        reset_state("VBOSS");
        struct BlindType blinds[GAME_BLIND_TYPE_COUNT];
        init_dummy_blinds(blinds);
        s_state.stage = GAME_STAGE_BLINDS;
        s_state.current_blinds[2] = blinds[GAME_BLIND_HOOK];
        s_state.wealth = 25;

        TEST_ASSERT(!voucher_can_reroll_boss(&s_state, false));
        voucher_redeem(&s_state, VOUCHER_DIRECTORS_CUT);
        TEST_ASSERT(voucher_can_reroll_boss(&s_state, false));

        int prev = s_state.current_blinds[2].type;
        TEST_ASSERT(voucher_reroll_boss(&s_state, blinds, false));
        TEST_ASSERT_EQ_INT(s_state.wealth, 15);
        TEST_ASSERT(s_state.current_blinds[2].type != prev);
        // Director's Cut is limited to 1x per ante
        TEST_ASSERT(!voucher_can_reroll_boss(&s_state, false));

        // New ante resets boss_rerolled_this_ante
        voucher_on_new_ante(&s_state);
        TEST_ASSERT(voucher_can_reroll_boss(&s_state, false));

        // Retcon allows unlimited rerolls per ante as long as funds allow
        voucher_redeem(&s_state, VOUCHER_RETCON);
        s_state.wealth = 25;
        TEST_ASSERT(voucher_reroll_boss(&s_state, blinds, false));
        TEST_ASSERT(voucher_can_reroll_boss(&s_state, false));
        TEST_ASSERT(voucher_reroll_boss(&s_state, blinds, false));
        TEST_ASSERT_EQ_INT(s_state.wealth, 5);
        // Now insufficient funds ($5 < $10) without Credit Card, allowed with Credit Card
        TEST_ASSERT(!voucher_can_reroll_boss(&s_state, false));
        TEST_ASSERT(voucher_can_reroll_boss(&s_state, true));
    }

    // ---------- Paint Brush / Palette ----------
    {
        reset_state("VPAINT");
        TEST_ASSERT_EQ_INT(s_state.base_hand_size, 8);
        voucher_redeem(&s_state, VOUCHER_PAINT_BRUSH);
        TEST_ASSERT_EQ_INT(s_state.base_hand_size, 9);
        voucher_redeem(&s_state, VOUCHER_PALETTE);
        TEST_ASSERT_EQ_INT(s_state.base_hand_size, 10);
    }

    if (g_test_failures == 0) printf("test_vouchers: OK\n");
    return g_test_failures;
}
