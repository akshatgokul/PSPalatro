// tests/test_challenge_rules.c -- c8: the nine challenge rules that used to be data only, plus pinned = unsellable.

#include "tests.h"
#include "../src/global.h"
#include "../src/core/save.h"
#include "../src/core/blinds.h"

static int idx(const char *id)
{
    for (int i = 0; i < CHALLENGE_COUNT; i++)
        if (strcmp(g_challenges[i].id, id) == 0) return i;
    g_test_failures++;
    printf("FAIL challenge %s missing\n", id);
    return 0;
}

static void start(const char *id)
{
    memset(&g_game_state, 0, sizeof(g_game_state));
    event_init();
    automated_event_clear();
    game_new_challenge_run(idx(id), "CHRULE");
}

static void t_flipped(void)
{
    TEST_CASE();
    start("c_xray_1");
    const struct ChallengeDef *ch = challenge_active();
    TEST_ASSERT_EQ_INT(ch->flipped_cards, 4);
    TEST_ASSERT(challenge_flip_card(ch, 0.0));
    TEST_ASSERT(challenge_flip_card(ch, 0.2499));
    TEST_ASSERT(!challenge_flip_card(ch, 0.25));
    TEST_ASSERT(!challenge_flip_card(NULL, 0.0));

    g_game_state.stage = GAME_STAGE_INGAME;
    int down = 0, n = 0;
    for (int round = 0; round < 40; round++)
    {
        g_game_state.hand.card_count = 0;
        g_game_state.current_deck.card_count = 0;
        for (int i = 0; i < 52; i++) g_game_state.current_deck.cards[g_game_state.current_deck.card_count++] = g_game_state.full_deck.cards[i];
        for (int i = 0; i < 8; i++)
        {
            game_draw_card_into_hand();
            down += g_game_state.hand.cards[g_game_state.hand.card_count - 1]->face_down;
            n++;
        }
    }
    TEST_ASSERT(down > n / 4 - n / 10 && down < n / 4 + n / 10);   // ~1 in 4 of 320 draws

    start("c_omelette_1");                                          // no flip rule: never face down
    g_game_state.stage = GAME_STAGE_INGAME;
    for (int i = 0; i < 52; i++) g_game_state.current_deck.cards[g_game_state.current_deck.card_count++] = g_game_state.full_deck.cards[i];
    for (int i = 0; i < 8; i++) { game_draw_card_into_hand(); TEST_ASSERT(!g_game_state.hand.cards[i]->face_down); }
}

static void t_chip_cap(void)
{
    TEST_CASE();
    start("c_rich_1");
    const struct ChallengeDef *ch = challenge_active();
    TEST_ASSERT_EQ_INT(g_game_state.wealth, 100);
    TEST_ASSERT(challenge_cap_chips(ch, 250.0, 100) == 100.0);
    TEST_ASSERT(challenge_cap_chips(ch, 60.0, 100) == 60.0);
    TEST_ASSERT(challenge_cap_chips(ch, 60.0, -5) == 0.0);          // in debt: no chips
    TEST_ASSERT(challenge_cap_chips(NULL, 250.0, 100) == 250.0);
    TEST_ASSERT(challenge_cap_chips(&g_challenges[idx("c_omelette_1")], 250.0, 1) == 250.0);
}

static void t_luxury_tax(void)
{
    TEST_CASE();
    start("c_luxury_1");
    TEST_ASSERT_EQ_INT(g_challenges[idx("c_luxury_1")].minus_hand_size_per_x_dollar, 5);
    g_game_state.wealth = 0;
    int base = game_util_get_hand_size();
    g_game_state.wealth = 4;
    TEST_ASSERT_EQ_INT(game_util_get_hand_size(), base);
    g_game_state.wealth = 5;
    TEST_ASSERT_EQ_INT(game_util_get_hand_size(), base - 1);
    g_game_state.wealth = 23;
    TEST_ASSERT_EQ_INT(game_util_get_hand_size(), base - 4);
    g_game_state.wealth = -20;
    TEST_ASSERT_EQ_INT(game_util_get_hand_size(), base);
    start("c_omelette_1");
    g_game_state.wealth = 100;
    TEST_ASSERT_EQ_INT(game_util_get_hand_size(), g_game_state.base_hand_size);
}

static void t_inflation(void)
{
    TEST_CASE();
    start("c_inflation_1");
    struct Tarot t; memset(&t, 0, sizeof(t));
    TEST_ASSERT_EQ_INT(g_game_state.inflation, 0);
    int p0 = game_util_get_tarot_buy_price(&t);
    TEST_ASSERT_EQ_INT(p0, 3);
    shop_inflate(&g_game_state);
    shop_inflate(&g_game_state);
    TEST_ASSERT_EQ_INT(g_game_state.inflation, 2);
    TEST_ASSERT_EQ_INT(game_util_get_tarot_buy_price(&t), 5);
    TEST_ASSERT_EQ_INT(game_util_get_voucher_buy_price(), 12);
    TEST_ASSERT_EQ_INT(shop_joker_buy_price(4, CARD_EDITION_BASE, 0), 6);
    TEST_ASSERT_EQ_INT(shop_apply_discount(10, 50), 6);            // (10 + 2 + 0.5) * 0.5 floored
    TEST_ASSERT_EQ_INT(shop_apply_discount(0, 50), 0);             // free stays free

    // save round trip, and a fresh run resets it
    size_t n = save_serialized_size(&g_game_state);
    uint8_t *buf = malloc(n);
    TEST_ASSERT(save_serialize(&g_game_state, buf, n));
    g_game_state.inflation = 0;
    TEST_ASSERT(save_deserialize(&g_game_state, buf, n));
    TEST_ASSERT_EQ_INT(g_game_state.inflation, 2);
    free(buf);
    start("c_inflation_1");
    TEST_ASSERT_EQ_INT(g_game_state.inflation, 0);
    TEST_ASSERT_EQ_INT(game_util_get_tarot_buy_price(&t), 3);

    // other challenges never inflate
    start("c_omelette_1");
    shop_inflate(&g_game_state);
    TEST_ASSERT_EQ_INT(g_game_state.inflation, 0);
}

static void t_typecast(void)
{
    TEST_CASE();
    start("c_typecast_1");
    struct Joker j; memset(&j, 0, sizeof(j)); j.type = JOKER_TYPE_JOKER;
    game_add_joker(&j);
    g_game_state.joker_slots = 5;
    g_game_state.ante = 3;
    deck_on_boss_defeat(&g_game_state);
    TEST_ASSERT(!g_game_state.jokers.jokers[0].eternal);
    TEST_ASSERT_EQ_INT(g_game_state.joker_slots, 5);
    g_game_state.ante = 4;
    deck_on_boss_defeat(&g_game_state);
    TEST_ASSERT(g_game_state.jokers.jokers[0].eternal);
    TEST_ASSERT_EQ_INT(g_game_state.joker_slots, 0);
    TEST_ASSERT(!game_util_is_joker_slot_available());
    TEST_ASSERT_EQ_INT(g_game_state.jokers.joker_count, 1);        // owned jokers stay

    start("c_omelette_1");
    game_add_joker(&j);
    g_game_state.ante = 4;
    deck_on_boss_defeat(&g_game_state);
    TEST_ASSERT(!g_game_state.jokers.jokers[0].eternal);
}

static void t_discard_cost(void)
{
    TEST_CASE();
    start("c_golden_needle_1");
    TEST_ASSERT_EQ_INT(challenge_discard_cost(challenge_active()), 1);
    g_game_state.stage = GAME_STAGE_INGAME;
    g_game_state.wealth = 10;
    g_game_state.current_discards = 3;
    g_game_state.selected_cards_count = 1;
    game_discard_selected_cards();
    TEST_ASSERT_EQ_INT(g_game_state.wealth, 9);
    TEST_ASSERT_EQ_INT(g_game_state.current_discards, 2);
    g_game_state.current_discards = 0;                              // no discard left: nothing charged
    game_discard_selected_cards();
    TEST_ASSERT_EQ_INT(g_game_state.wealth, 9);

    start("c_omelette_1");
    g_game_state.stage = GAME_STAGE_INGAME;
    g_game_state.wealth = 10; g_game_state.current_discards = 3; g_game_state.selected_cards_count = 1;
    game_discard_selected_cards();
    TEST_ASSERT_EQ_INT(g_game_state.wealth, 10);
}

static void t_double_or_nothing(void)
{
    TEST_CASE();
    start("c_double_nothing_1");
    TEST_ASSERT(challenge_debuff_played_cards(challenge_active()));
    struct Card *card = g_game_state.full_deck.cards[0];
    card->perma_debuff = true;
    // a perma-debuffed card stays debuffed with no Boss, and after the blind-start / defeat clears
    card->debuffed = false;
    blind_debuff_card(&g_game_state, card, false, false);
    TEST_ASSERT(card->debuffed);
    blind_on_defeat(&g_game_state);
    TEST_ASSERT(card->debuffed);
    TEST_ASSERT(!g_game_state.full_deck.cards[1]->debuffed);

    // save round trip (deck card flags)
    size_t n = save_serialized_size(&g_game_state);
    uint8_t *buf = malloc(n);
    TEST_ASSERT(save_serialize(&g_game_state, buf, n));
    card->perma_debuff = card->debuffed = false;
    TEST_ASSERT(save_deserialize(&g_game_state, buf, n));
    TEST_ASSERT(g_game_state.all_cards.cards[0].perma_debuff && g_game_state.all_cards.cards[0].debuffed);
    TEST_ASSERT(!g_game_state.all_cards.cards[1].perma_debuff);
    free(buf);

    start("c_omelette_1");
    TEST_ASSERT(!challenge_debuff_played_cards(challenge_active()));
    TEST_ASSERT(!g_game_state.all_cards.cards[0].perma_debuff);
}

static void t_all_eternal(void)
{
    TEST_CASE();
    start("c_non_perishable_1");
    struct Joker j;
    memset(&j, 0, sizeof(j));
    stake_roll_joker_stickers(&g_game_state, &j);                   // shop / pack jokers
    TEST_ASSERT(j.eternal);
    int before = g_game_state.jokers.joker_count;
    g_game_state.joker_slots = 10;
    game_add_new_joker(JOKER_TYPE_JOKER);                           // Judgement / Riff-raff style creation
    TEST_ASSERT_EQ_INT(g_game_state.jokers.joker_count, before + 1);
    TEST_ASSERT(g_game_state.jokers.jokers[before].eternal);
    TEST_ASSERT(!stake_joker_can_sell(&g_game_state.jokers.jokers[before]));

    start("c_omelette_1");
    memset(&j, 0, sizeof(j));
    stake_roll_joker_stickers(&g_game_state, &j);
    TEST_ASSERT(!j.eternal);
}

static void t_pinned_sell(void)
{
    TEST_CASE();
    start("c_knife_1");
    TEST_ASSERT(g_game_state.jokers.jokers[0].pinned);
    int wealth = g_game_state.wealth;
    g_game_state.highlighted_item = 0;
    game_sell_joker();
    TEST_ASSERT_EQ_INT(g_game_state.jokers.joker_count, 1);
    TEST_ASSERT_EQ_INT(g_game_state.wealth, wealth);
}

int test_challenge_rules(void)
{
    g_test_failures = 0;
    t_flipped();
    t_chip_cap();
    t_luxury_tax();
    t_inflation();
    t_typecast();
    t_discard_cost();
    t_double_or_nothing();
    t_all_eternal();
    t_pinned_sell();
    game_new_run(DECK_RED, STAKE_WHITE, "CHRULE");
    return g_test_failures;
}
