// tests/test_audit.c — regression assertions locking down src/core numeric tables
// against vanilla Balatro Lua (balatro_src/game.lua, card.lua, misc_functions.lua,
// common_events.lua).

#include "tests.h"

#include "core/stakes.h"
#include "core/vouchers.h"
#include "core/tags.h"
#include "core/decks.h"
#include "core/shop.h"
#include "core/cashout.h"

static void audit_stake_ante_amounts(void)
{
    TEST_CASE();
    // balatro_src/functions/misc_functions.lua:827-829 (scaling == 1)
    static const double s1[9] = { 100, 300, 800, 2000, 5000, 11000, 20000, 35000, 50000 };
    // balatro_src/functions/misc_functions.lua:837-839 (scaling == 2)
    static const double s2[9] = { 100, 300, 900, 2600, 8000, 20000, 36000, 60000, 100000 };
    // balatro_src/functions/misc_functions.lua:847-849 (scaling == 3)
    static const double s3[9] = { 100, 300, 1000, 3200, 9000, 25000, 60000, 110000, 200000 };

    for (int ante = 0; ante <= 8; ante++)
    {
        TEST_ASSERT_EQ_DBL(stake_ante_base_score(0, ante), s1[ante], 1e-6);
        TEST_ASSERT_EQ_DBL(stake_ante_base_score(1, ante), s2[ante], 1e-6);
        TEST_ASSERT_EQ_DBL(stake_ante_base_score(2, ante), s3[ante], 1e-6);
    }

    // Red Stake+: Small Blind gives $0 instead of $3
    TEST_ASSERT_EQ_INT(stake_small_blind_reward(STAKE_WHITE), 3);
    TEST_ASSERT_EQ_INT(stake_small_blind_reward(STAKE_RED), 0);
}

static void audit_shop_and_pricing(void)
{
    TEST_CASE();
    // balatro_src/card.lua:362-363: foil +2, holo +3, polychrome +5, negative +5
    TEST_ASSERT_EQ_INT(shop_edition_surcharge(CARD_EDITION_BASE), 0);
    TEST_ASSERT_EQ_INT(shop_edition_surcharge(CARD_EDITION_FOIL), 2);
    TEST_ASSERT_EQ_INT(shop_edition_surcharge(CARD_EDITION_HOLOGRAPHIC), 3);
    TEST_ASSERT_EQ_INT(shop_edition_surcharge(CARD_EDITION_POLYCHROME), 5);
    TEST_ASSERT_EQ_INT(shop_edition_surcharge(CARD_EDITION_NEGATIVE), 5);

    // balatro_src/card.lua:365: math.max(1, math.floor((cost + 0.5)*(100 - disc)/100))
    TEST_ASSERT_EQ_INT(shop_apply_discount(10, 0), 10);
    TEST_ASSERT_EQ_INT(shop_apply_discount(10, 25), 7);
    TEST_ASSERT_EQ_INT(shop_apply_discount(10, 50), 5);
    TEST_ASSERT_EQ_INT(shop_apply_discount(1, 50), 1);

    // balatro_src/card.lua:371: math.max(1, math.floor(cost/2)) + extra_value
    TEST_ASSERT_EQ_INT(shop_joker_sell_price(1, 0), 1);
    TEST_ASSERT_EQ_INT(shop_joker_sell_price(5, 0), 2);
    TEST_ASSERT_EQ_INT(shop_joker_sell_price(6, 3), 6);
}

static void audit_vouchers_and_rates(void)
{
    TEST_CASE();
    struct GameState gs;
    memset(&gs, 0, sizeof(gs));

    // All 32 vouchers cost $10 (balatro_src/game.lua P_CENTERS v_*)
    for (int i = 0; i < VOUCHER_TYPE_COUNT; i++)
    {
        TEST_ASSERT_EQ_INT(g_voucher_defs[i].cost, 10);
    }

    // balatro_src/game.lua:1850-1857 defaults
    TEST_ASSERT_EQ_INT(voucher_interest_cap(&gs), 25);
    TEST_ASSERT_EQ_INT(voucher_edition_rate(&gs), 1);
    TEST_ASSERT_EQ_INT(voucher_discount_percent(&gs), 0);
    TEST_ASSERT_EQ_DBL(voucher_tarot_rate(&gs), 4.0, 1e-6);
    TEST_ASSERT_EQ_DBL(voucher_planet_rate(&gs), 4.0, 1e-6);
    TEST_ASSERT_EQ_DBL(voucher_playing_card_rate(&gs), 0.0, 1e-6);

    // Tier 1 / Tier 2 passive rates
    gs.vouchers_owned[VOUCHER_SEED_MONEY] = true;
    TEST_ASSERT_EQ_INT(voucher_interest_cap(&gs), 50);
    gs.vouchers_owned[VOUCHER_MONEY_TREE] = true;
    TEST_ASSERT_EQ_INT(voucher_interest_cap(&gs), 100);

    gs.vouchers_owned[VOUCHER_HONE] = true;
    TEST_ASSERT_EQ_INT(voucher_edition_rate(&gs), 2);
    gs.vouchers_owned[VOUCHER_GLOW_UP] = true;
    TEST_ASSERT_EQ_INT(voucher_edition_rate(&gs), 4);

    gs.vouchers_owned[VOUCHER_TAROT_MERCHANT] = true;
    TEST_ASSERT_EQ_DBL(voucher_tarot_rate(&gs), 9.6, 1e-6);
    gs.vouchers_owned[VOUCHER_TAROT_TYCOON] = true;
    TEST_ASSERT_EQ_DBL(voucher_tarot_rate(&gs), 32.0, 1e-6);

    gs.vouchers_owned[VOUCHER_PLANET_MERCHANT] = true;
    TEST_ASSERT_EQ_DBL(voucher_planet_rate(&gs), 9.6, 1e-6);
    gs.vouchers_owned[VOUCHER_PLANET_TYCOON] = true;
    TEST_ASSERT_EQ_DBL(voucher_planet_rate(&gs), 32.0, 1e-6);

    gs.vouchers_owned[VOUCHER_MAGIC_TRICK] = true;
    TEST_ASSERT_EQ_DBL(voucher_playing_card_rate(&gs), 4.0, 1e-6);
}

static void audit_tags_and_cashout(void)
{
    TEST_CASE();
    // balatro_src/game.lua:223-249 P_TAGS min_ante
    static const int expected_min_ante[TAG_TYPE_COUNT] = {
        1, 1, 2, 1, 1, 1, 1, 1, 1, 2, 1, 2,
        2, 2, 2, 2, 1, 1, 1, 1, 2, 1, 2, 1
    };
    for (int i = 0; i < TAG_TYPE_COUNT; i++)
    {
        TEST_ASSERT_EQ_INT(g_tag_defs[i].min_ante, expected_min_ante[i]);
    }

    // balatro_src/game.lua P_TAGS config values
    TEST_ASSERT_EQ_INT(TAG_ECONOMY_MAX_GAIN, 40);
    TEST_ASSERT_EQ_INT(TAG_JUGGLE_HAND_BONUS, 3);
    TEST_ASSERT_EQ_INT(TAG_SKIP_MONEY_PER_SKIP, 5);
    TEST_ASSERT_EQ_INT(TAG_ORBITAL_LEVELS, 3);

    // Cashout interest: $1 per $5, capped by interest_cap ($25 default -> $5)
    TEST_ASSERT_EQ_INT(cashout_interest(24, 1, 25), 4);
    TEST_ASSERT_EQ_INT(cashout_interest(25, 1, 25), 5);
    TEST_ASSERT_EQ_INT(cashout_interest(100, 1, 25), 5);
    TEST_ASSERT_EQ_INT(cashout_interest(100, 1, 50), 10);
    TEST_ASSERT_EQ_INT(cashout_interest(100, 1, 100), 20);

    // Decks: normal vs Green Deck hand/discard bonuses, Plasma ante scaling, Ghost spectral rate
    struct GameState gs;
    memset(&gs, 0, sizeof(gs));
    gs.selected_deck = DECK_RED;
    TEST_ASSERT(deck_has_interest(&gs));
    TEST_ASSERT_EQ_INT(deck_money_per_hand(&gs), 1);
    TEST_ASSERT_EQ_INT(deck_money_per_discard(&gs), 0);
    TEST_ASSERT_EQ_DBL(deck_ante_scaling(&gs), 1.0, 1e-6);
    TEST_ASSERT_EQ_DBL(deck_spectral_rate(&gs), 0.0, 1e-6);

    gs.selected_deck = DECK_GREEN;
    TEST_ASSERT(!deck_has_interest(&gs));
    TEST_ASSERT_EQ_INT(deck_money_per_hand(&gs), 2);
    TEST_ASSERT_EQ_INT(deck_money_per_discard(&gs), 1);

    gs.selected_deck = DECK_PLASMA;
    TEST_ASSERT_EQ_DBL(deck_ante_scaling(&gs), 2.0, 1e-6);

    gs.selected_deck = DECK_GHOST;
    TEST_ASSERT_EQ_DBL(deck_spectral_rate(&gs), 2.0, 1e-6);
}

int test_audit(void)
{
    g_test_failures = 0;
    audit_stake_ante_amounts();
    audit_shop_and_pricing();
    audit_vouchers_and_rates();
    audit_tags_and_cashout();
    return g_test_failures;
}
