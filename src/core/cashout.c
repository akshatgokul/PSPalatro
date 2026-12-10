#include "cashout.h"

// core/cashout.c

int cashout_interest(int wealth, int interest_amount, int interest_cap)
{
    if (wealth <= 0 || interest_amount <= 0) return 0;

    int units = wealth / 5;                 // vanilla: floor(money/5)
    int max_units = interest_cap / 5;
    if (units > max_units) units = max_units;

    return units * interest_amount;
}

int cashout_delayed_grat(int discards_left, int discards_used, int extra)
{
    if (discards_used != 0 || discards_left <= 0) return 0;

    return discards_left * extra;
}

int cashout_golden_joker(void)
{
    return 4;
}

int cashout_rocket(int dollars)
{
    return dollars;
}

int cashout_to_the_moon_rate(int copies)
{
    return 1 + copies;   // vanilla interest_amount, +1 per To the Moon
}
