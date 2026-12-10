// tests/test_cashout.c — vanilla-exact end-of-round payout math (§1.1 #10
// regression coverage + To the Moon interest-rate semantics).

#include "tests.h"
#include "../src/core/cashout.h"

int test_cashout(void)
{
    g_test_failures = 0;

    // ---------- interest: $1 per $5, capped at $5 by default ----------
    TEST_ASSERT_EQ_INT(cashout_interest(0, 1, 25), 0);
    TEST_ASSERT_EQ_INT(cashout_interest(4, 1, 25), 0);       // not yet $5
    TEST_ASSERT_EQ_INT(cashout_interest(5, 1, 25), 1);
    TEST_ASSERT_EQ_INT(cashout_interest(12, 1, 25), 2);
    TEST_ASSERT_EQ_INT(cashout_interest(25, 1, 25), 5);
    TEST_ASSERT_EQ_INT(cashout_interest(100, 1, 25), 5);     // cap kicks in

    // negative / zero wealth never pays
    TEST_ASSERT_EQ_INT(cashout_interest(-3, 1, 25), 0);

    // ---------- To the Moon raises the interest rate ----------
    TEST_ASSERT_EQ_INT(cashout_to_the_moon_rate(0), 1);
    TEST_ASSERT_EQ_INT(cashout_to_the_moon_rate(1), 2);
    TEST_ASSERT_EQ_INT(cashout_to_the_moon_rate(3), 4);

    // one To the Moon at $25 wealth doubles the (capped) interest
    TEST_ASSERT_EQ_INT(cashout_interest(25, cashout_to_the_moon_rate(1), 25), 10);
    // $12 wealth, one To the Moon: 2 * floor(12/5) = 4
    TEST_ASSERT_EQ_INT(cashout_interest(12, cashout_to_the_moon_rate(1), 25), 4);

    // ---------- Delayed Gratification: $2 per REMAINING discard ----------
    TEST_ASSERT_EQ_INT(cashout_delayed_grat(3, 0, 2), 6);
    TEST_ASSERT_EQ_INT(cashout_delayed_grat(0, 0, 2), 0);   // nothing left
    TEST_ASSERT_EQ_INT(cashout_delayed_grat(3, 1, 2), 0);   // used a discard
    TEST_ASSERT_EQ_INT(cashout_delayed_grat(3, 0, 0), 0);

    // ---------- Rocket / Golden Joker ----------
    TEST_ASSERT_EQ_INT(cashout_rocket(1), 1);               // fresh Rocket pays $1
    TEST_ASSERT_EQ_INT(cashout_rocket(5), 5);                // after two bosses: 1+2+2
    TEST_ASSERT_EQ_INT(cashout_golden_joker(), 4);

    // ---------- combined round math: regression for the old double-count ----------
    // wealth $20, 2 discards left, none used, fresh Rocket + Golden Joker:
    //   interest 4 + delayed grat 4 + rocket 1 + golden 4 = 13
    {
        int total = 0;
        total += cashout_interest(20, cashout_to_the_moon_rate(0), 25);
        total += cashout_delayed_grat(2, 0, 2);
        total += cashout_rocket(1);
        total += cashout_golden_joker();
        TEST_ASSERT_EQ_INT(total, 13);
    }

    if (g_test_failures == 0) printf("test_cashout: OK\n");
    return g_test_failures;
}
