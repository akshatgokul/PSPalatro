#include "shop.h"
#include "decks.h"

// core/shop.c

#include <math.h>

int shop_edition_surcharge(int edition)
{
    switch (edition)
    {
        case CARD_EDITION_FOIL:          return 2;
        case CARD_EDITION_HOLOGRAPHIC:   return 3;
        case CARD_EDITION_POLYCHROME:    return 5;
        case CARD_EDITION_NEGATIVE:      return 5;
    }
    return 0;
}

static int s_inflation;

void shop_set_inflation(int inflation) { s_inflation = inflation > 0 ? inflation : 0; }

void shop_inflate(struct GameState *state)
{
    state->inflation = MIN(127, MAX(0, state->inflation) + challenge_inflation_step(challenge_active()));
    shop_set_inflation(state->inflation);
}

int shop_apply_discount(int price, int discount_percent)
{
    if (price == 0) return 0;   // Astronomer free items
    price += s_inflation;
    if (discount_percent <= 0) return price;

    return MAX(1, (int)floor((double)(price + 0.5) * (100.0 - (double)discount_percent) / 100.0));
}

int shop_joker_buy_price(int base_value, int edition, int discount_percent)
{
    int price = base_value + shop_edition_surcharge(edition);
    return shop_apply_discount(price, discount_percent);
}

int shop_joker_sell_price(int buy_price, int sell_bonus)
{
    return MAX(1, buy_price / 2) + sell_bonus;
}
