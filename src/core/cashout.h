#pragma once

// core/cashout.h — pure end-of-round payout math (vanilla-exact).
//
// Vanilla (state_events.lua evaluate_round):
//   interest = interest_amount * min(floor(money/5), interest_cap/5)
//   interest_amount starts at 1; each To the Moon adds 1
//   Delayed Gratification: $2 per REMAINING discard if none used this round
//   Rocket: pays its current dollars ($1 base, +$2 per Boss defeated)
//   Golden Joker: $4

#include "state.h"

// Interest for `wealth` with a per-$5 rate of `interest_amount` and a
// wealth cap of `interest_cap` (vanilla defaults: 1 and 25).
int cashout_interest(int wealth, int interest_amount, int interest_cap);

// Delayed Gratification: extra per remaining discard, paid only when no
// discards were used this round (vanilla extra = 2).
int cashout_delayed_grat(int discards_left, int discards_used, int extra);

// Golden Joker flat payout.
int cashout_golden_joker(void);

// Rocket current payout (its param holds the running dollars).
int cashout_rocket(int dollars);

// To the Moon contribution to the interest rate (per copy held).
int cashout_to_the_moon_rate(int copies);
