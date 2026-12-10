#pragma once

// core/shop.h — pure buy/sell pricing rules (vanilla-exact).
//
// Vanilla Card:set_cost:
//   cost  = max(1, floor((base_cost + edition_surcharge + 0.5)
//                        * (100 - discount_percent) / 100))
//   sell  = max(1, floor(cost / 2)) + sell_bonus
// Edition surcharges: Foil +$2, Holographic +$3, Polychrome +$5, Negative +$5.

#include "state.h"

// Inflation challenge: extra_cost added to every price before the discount (Card.extra_cost = G.GAME.inflation).
// shop_set_inflation mirrors GameState.inflation (call after a new run / load); shop_inflate bumps it by the
// active challenge's step (0 outside Inflation) and re-mirrors.
void shop_set_inflation(int inflation);
void shop_inflate(struct GameState *state);

// $ surcharge added by an edition (0 for CARD_EDITION_BASE).
int shop_edition_surcharge(int edition);

// Final shop price of a joker given its base value, edition and the run's
// voucher discount percent (0 / 25 Clearance Sale / 50 Liquidation).
int shop_joker_buy_price(int base_value, int edition, int discount_percent);

// Sell price of a joker given what it cost and accumulated sell bonuses
// (Egg, Gift Card).
int shop_joker_sell_price(int buy_price, int sell_bonus);

// Apply the voucher discount to any already-computed price (tarots,
// planets, boosters). Minimum $1 like vanilla.
int shop_apply_discount(int price, int discount_percent);
