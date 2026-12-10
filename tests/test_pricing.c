// tests/test_pricing.c — vanilla-exact buy/sell pricing (§2.7).
//
// Vanilla Card:set_cost:
//   cost = max(1, floor((base + edition_surcharge + 0.5) * (100 - discount)/100))
//   sell = max(1, floor(cost/2)) + sell_bonus

#include "tests.h"
#include "../src/core/shop.h"

int test_pricing(void)
{
    g_test_failures = 0;

    // ---------- edition surcharges ----------
    TEST_ASSERT_EQ_INT(shop_edition_surcharge(CARD_EDITION_BASE), 0);
    TEST_ASSERT_EQ_INT(shop_edition_surcharge(CARD_EDITION_FOIL), 2);
    TEST_ASSERT_EQ_INT(shop_edition_surcharge(CARD_EDITION_HOLOGRAPHIC), 3);
    TEST_ASSERT_EQ_INT(shop_edition_surcharge(CARD_EDITION_POLYCHROME), 5);
    TEST_ASSERT_EQ_INT(shop_edition_surcharge(CARD_EDITION_NEGATIVE), 5);

    // ---------- buy prices (no discount) ----------
    TEST_ASSERT_EQ_INT(shop_joker_buy_price(4, CARD_EDITION_BASE, 0), 4);
    TEST_ASSERT_EQ_INT(shop_joker_buy_price(4, CARD_EDITION_FOIL, 0), 6);
    TEST_ASSERT_EQ_INT(shop_joker_buy_price(4, CARD_EDITION_HOLOGRAPHIC, 0), 7);
    TEST_ASSERT_EQ_INT(shop_joker_buy_price(4, CARD_EDITION_POLYCHROME, 0), 9);
    TEST_ASSERT_EQ_INT(shop_joker_buy_price(4, CARD_EDITION_NEGATIVE, 0), 9);
    TEST_ASSERT_EQ_INT(shop_joker_buy_price(8, CARD_EDITION_BASE, 0), 8);

    // ---------- voucher discounts ----------
    // base 4 + foil 2 = 6; 25% off -> floor(6.5 * 0.75) = 4
    TEST_ASSERT_EQ_INT(shop_joker_buy_price(4, CARD_EDITION_FOIL, 25), 4);
    // 50% off -> floor(6.5 * 0.5) = 3
    TEST_ASSERT_EQ_INT(shop_joker_buy_price(4, CARD_EDITION_FOIL, 50), 3);
    // expensive joker: base 10 poly (15); 25% -> floor(15.5*.75) = 11
    TEST_ASSERT_EQ_INT(shop_joker_buy_price(10, CARD_EDITION_POLYCHROME, 25), 11);
    // $1 minimum even at 50% off a $1 card
    TEST_ASSERT_EQ_INT(shop_apply_discount(1, 50), 1);
    TEST_ASSERT_EQ_INT(shop_apply_discount(1, 25), 1);
    // discount application to plain prices
    TEST_ASSERT_EQ_INT(shop_apply_discount(4, 25), 3);
    TEST_ASSERT_EQ_INT(shop_apply_discount(4, 50), 2);

    // ---------- sell prices ----------
    TEST_ASSERT_EQ_INT(shop_joker_sell_price(4, 0), 2);
    TEST_ASSERT_EQ_INT(shop_joker_sell_price(9, 0), 4);
    TEST_ASSERT_EQ_INT(shop_joker_sell_price(1, 0), 1);       // floor(1/2)=0 -> min 1
    TEST_ASSERT_EQ_INT(shop_joker_sell_price(4, 3), 5);       // + Egg sell bonus
    TEST_ASSERT_EQ_INT(shop_joker_sell_price(6, 6), 9);      // + accumulated Gift Card

    if (g_test_failures == 0) printf("test_pricing: OK\n");
    return g_test_failures;
}
