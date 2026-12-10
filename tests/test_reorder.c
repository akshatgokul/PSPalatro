// tests/test_reorder.c — Controls and layout: reorder state machine,
// Blueprint/Brainstorm neighbour changes, edge slots, busy refusal, save round-trip.

#include "tests.h"
#include <string.h>
#include "../src/global.h"
#include "../src/core/save.h"

static void setup_jokers(int t0, int t1, int t2)
{
    memset(&g_game_state, 0, sizeof(g_game_state));
    automated_event_clear();
    g_game_state.joker_slots = 5;
    g_game_state.jokers.joker_count = 3;
    g_game_state.jokers.jokers[0].type = t0;
    g_game_state.jokers.jokers[1].type = t1;
    g_game_state.jokers.jokers[2].type = t2;
    g_game_state.reorder_origin = -1;
}

static void test_joker_reorder_confirm_and_cancel(void)
{
    TEST_CASE();
    setup_jokers(JOKER_TYPE_JOKER, JOKER_TYPE_EGG, JOKER_TYPE_BARON);

    TEST_ASSERT(game_reorder_begin(EVENT_CARD_LOCATION_JOKER, 0));
    TEST_ASSERT(g_game_state.moving_card);
    TEST_ASSERT_EQ_INT(g_game_state.highlighted_item, 0);

    // Move right twice: [JOKER, EGG, BARON] -> [EGG, BARON, JOKER]
    TEST_ASSERT(game_reorder_step(1));
    TEST_ASSERT_EQ_INT(g_game_state.highlighted_item, 1);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[0].type, JOKER_TYPE_EGG);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[1].type, JOKER_TYPE_JOKER);

    TEST_ASSERT(game_reorder_step(1));
    TEST_ASSERT_EQ_INT(g_game_state.highlighted_item, 2);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[2].type, JOKER_TYPE_JOKER);

    // Confirm keeps new order
    TEST_ASSERT(game_reorder_confirm());
    TEST_ASSERT(!g_game_state.moving_card);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[0].type, JOKER_TYPE_EGG);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[1].type, JOKER_TYPE_BARON);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[2].type, JOKER_TYPE_JOKER);

    // Pick up index 2, move left twice, then cancel -> restores [EGG, BARON, JOKER]
    TEST_ASSERT(game_reorder_begin(EVENT_CARD_LOCATION_JOKER, 2));
    TEST_ASSERT(game_reorder_step(-1));
    TEST_ASSERT(game_reorder_step(-1));
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[0].type, JOKER_TYPE_JOKER);

    TEST_ASSERT(game_reorder_cancel());
    TEST_ASSERT(!g_game_state.moving_card);
    TEST_ASSERT_EQ_INT(g_game_state.highlighted_item, 2);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[0].type, JOKER_TYPE_EGG);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[1].type, JOKER_TYPE_BARON);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[2].type, JOKER_TYPE_JOKER);
}

static void test_blueprint_and_brainstorm_neighbour_changes(void)
{
    TEST_CASE();
    // [Blueprint, Joker, Half Joker]: Blueprint at 0 copies Joker (right neighbour)
    setup_jokers(JOKER_TYPE_BLUEPRINT, JOKER_TYPE_JOKER, JOKER_TYPE_HALF_JOKER);
    TEST_ASSERT_EQ_INT(game_util_get_joker_type(0), JOKER_TYPE_JOKER);

    // Move Blueprint right to index 1: [Joker, Blueprint, Half Joker] -> copies Half Joker
    TEST_ASSERT(game_reorder_begin(EVENT_CARD_LOCATION_JOKER, 0));
    TEST_ASSERT(game_reorder_step(1));
    TEST_ASSERT(game_reorder_confirm());
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[1].type, JOKER_TYPE_BLUEPRINT);
    TEST_ASSERT_EQ_INT(game_util_get_joker_type(1), JOKER_TYPE_HALF_JOKER);

    // Move Blueprint right to index 2 (edge): copies nothing (resolves to -1)
    TEST_ASSERT(game_reorder_begin(EVENT_CARD_LOCATION_JOKER, 1));
    TEST_ASSERT(game_reorder_step(1));
    TEST_ASSERT(game_reorder_confirm());
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[2].type, JOKER_TYPE_BLUEPRINT);
    TEST_ASSERT_EQ_INT(game_util_get_joker_type(2), -1);

    // Brainstorm copies leftmost joker (index 0)
    setup_jokers(JOKER_TYPE_JOKER, JOKER_TYPE_HALF_JOKER, JOKER_TYPE_BRAINSTORM);
    TEST_ASSERT_EQ_INT(game_util_get_joker_type(2), JOKER_TYPE_JOKER);

    // Move Half Joker left to index 0 -> Brainstorm now copies Half Joker
    TEST_ASSERT(game_reorder_begin(EVENT_CARD_LOCATION_JOKER, 1));
    TEST_ASSERT(game_reorder_step(-1));
    TEST_ASSERT(game_reorder_confirm());
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[0].type, JOKER_TYPE_HALF_JOKER);
    TEST_ASSERT_EQ_INT(game_util_get_joker_type(2), JOKER_TYPE_HALF_JOKER);
}

static void test_consumables_and_hand_reorder(void)
{
    TEST_CASE();
    memset(&g_game_state, 0, sizeof(g_game_state));
    automated_event_clear();
    g_game_state.reorder_origin = -1;

    // Consumables: 2 items
    g_game_state.consumables.item_count = 2;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_FOOL;
    g_game_state.consumables.items[1].type = ITEM_TYPE_PLANET;
    g_game_state.consumables.items[1].planet.type = PLANET_TYPE_PLUTO;

    TEST_ASSERT(game_reorder_begin(EVENT_CARD_LOCATION_CONSUMABLES, 0));
    TEST_ASSERT(game_reorder_step(1));
    TEST_ASSERT(game_reorder_confirm());
    TEST_ASSERT_EQ_INT(g_game_state.consumables.items[0].type, ITEM_TYPE_PLANET);
    TEST_ASSERT_EQ_INT(g_game_state.consumables.items[1].type, ITEM_TYPE_TAROT);

    // Hand cards: 3 cards
    struct Card c0, c1, c2;
    memset(&c0, 0, sizeof(c0));
    memset(&c1, 0, sizeof(c1));
    memset(&c2, 0, sizeof(c2));
    c0.rank = CARD_RANK_ACE;
    c1.rank = CARD_RANK_KING;
    c2.rank = CARD_RANK_QUEEN;
    g_game_state.hand.card_count = 3;
    g_game_state.hand.cards[0] = &c0;
    g_game_state.hand.cards[1] = &c1;
    g_game_state.hand.cards[2] = &c2;

    TEST_ASSERT(game_reorder_begin(EVENT_CARD_LOCATION_HAND, 2));
    TEST_ASSERT(game_reorder_step(-1));
    TEST_ASSERT(game_reorder_confirm());
    TEST_ASSERT_EQ_INT(g_game_state.hand.cards[0]->rank, CARD_RANK_ACE);
    TEST_ASSERT_EQ_INT(g_game_state.hand.cards[1]->rank, CARD_RANK_QUEEN);
    TEST_ASSERT_EQ_INT(g_game_state.hand.cards[2]->rank, CARD_RANK_KING);

    // Cancel on hand restores order
    TEST_ASSERT(game_reorder_begin(EVENT_CARD_LOCATION_HAND, 1));
    TEST_ASSERT(game_reorder_step(-1));
    TEST_ASSERT_EQ_INT(g_game_state.hand.cards[0]->rank, CARD_RANK_QUEEN);
    TEST_ASSERT(game_reorder_cancel());
    TEST_ASSERT_EQ_INT(g_game_state.hand.cards[0]->rank, CARD_RANK_ACE);
    TEST_ASSERT_EQ_INT(g_game_state.hand.cards[1]->rank, CARD_RANK_QUEEN);
}

static void test_edge_slots_and_busy_refusal(void)
{
    TEST_CASE();
    setup_jokers(JOKER_TYPE_JOKER, JOKER_TYPE_EGG, JOKER_TYPE_BARON);

    // Left edge (index 0) cannot move left
    TEST_ASSERT(game_reorder_begin(EVENT_CARD_LOCATION_JOKER, 0));
    TEST_ASSERT(!game_reorder_step(-1));
    TEST_ASSERT_EQ_INT(g_game_state.highlighted_item, 0);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[0].type, JOKER_TYPE_JOKER);
    TEST_ASSERT(game_reorder_confirm());

    // Right edge (index 2) cannot move right
    TEST_ASSERT(game_reorder_begin(EVENT_CARD_LOCATION_JOKER, 2));
    TEST_ASSERT(!game_reorder_step(1));
    TEST_ASSERT_EQ_INT(g_game_state.highlighted_item, 2);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[2].type, JOKER_TYPE_BARON);
    TEST_ASSERT(game_reorder_confirm());

    // Refusal while an automated event is running
    automated_event_set(AUTOMATED_EVENT_WAIT, 1, 10);
    TEST_ASSERT(game_is_busy());
    TEST_ASSERT(!game_reorder_begin(EVENT_CARD_LOCATION_JOKER, 0));
    TEST_ASSERT(!g_game_state.moving_card);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[0].type, JOKER_TYPE_JOKER);

    automated_event_clear();
    TEST_ASSERT(!game_is_busy());
    TEST_ASSERT(game_reorder_begin(EVENT_CARD_LOCATION_JOKER, 0));
    TEST_ASSERT(game_reorder_step(1));
    TEST_ASSERT(game_reorder_confirm());
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[0].type, JOKER_TYPE_EGG);
}

static void test_reordered_jokers_save_roundtrip(void)
{
    TEST_CASE();
    setup_jokers(JOKER_TYPE_BLUEPRINT, JOKER_TYPE_EGG, JOKER_TYPE_BARON);
    g_game_state.ante = 2;
    g_game_state.round = 4;
    g_game_state.stage = GAME_STAGE_BLINDS;
    g_game_state.sub_stage = GAME_SUBSTAGE_BLINDS_DEFAULT;
    rng_set_seed("RO17SAVE");

    // Reorder [Blueprint, Egg, Baron] -> [Egg, Baron, Blueprint]
    TEST_ASSERT(game_reorder_begin(EVENT_CARD_LOCATION_JOKER, 0));
    TEST_ASSERT(game_reorder_step(1));
    TEST_ASSERT(game_reorder_step(1));
    TEST_ASSERT(game_reorder_confirm());

    size_t sz = save_serialized_size(&g_game_state);
    TEST_ASSERT(sz > 0 && sz <= 65536);

    static uint8_t buf[65536];
    TEST_ASSERT(save_serialize(&g_game_state, buf, sz));

    static struct GameState loaded;
    memset(&loaded, 0, sizeof(loaded));
    TEST_ASSERT(save_deserialize(&loaded, buf, sz));
    TEST_ASSERT_EQ_INT(loaded.jokers.joker_count, 3);
    TEST_ASSERT_EQ_INT(loaded.jokers.jokers[0].type, JOKER_TYPE_EGG);
    TEST_ASSERT_EQ_INT(loaded.jokers.jokers[1].type, JOKER_TYPE_BARON);
    TEST_ASSERT_EQ_INT(loaded.jokers.jokers[2].type, JOKER_TYPE_BLUEPRINT);
}

// A pick-up moves the selected card with its flag and never touches the selection count.
static void test_hand_reorder_keeps_selection(void)
{
    TEST_CASE();
    memset(&g_game_state, 0, sizeof(g_game_state));
    automated_event_clear();
    g_game_state.reorder_origin = -1;

    static struct Card c[3];
    memset(c, 0, sizeof(c));
    for (int i = 0; i < 3; i++) g_game_state.hand.cards[i] = &c[i];
    g_game_state.hand.card_count = 3;
    c[0].selected = true;
    c[2].selected = true;
    g_game_state.selected_cards_count = 2;

    TEST_ASSERT(game_reorder_begin(EVENT_CARD_LOCATION_HAND, 0));
    TEST_ASSERT(game_reorder_step(1));
    TEST_ASSERT(game_reorder_cancel());
    TEST_ASSERT(g_game_state.hand.cards[0] == &c[0] && g_game_state.hand.cards[1] == &c[1]);
    TEST_ASSERT(c[0].selected && !c[1].selected && c[2].selected);
    TEST_ASSERT_EQ_INT(g_game_state.selected_cards_count, 2);

    TEST_ASSERT(game_reorder_begin(EVENT_CARD_LOCATION_HAND, 0));
    TEST_ASSERT(game_reorder_step(1));
    TEST_ASSERT(game_reorder_confirm());
    TEST_ASSERT(g_game_state.hand.cards[1] == &c[0] && g_game_state.hand.cards[1]->selected);
    TEST_ASSERT_EQ_INT(g_game_state.highlighted_item, 1);
    TEST_ASSERT_EQ_INT(g_game_state.selected_cards_count, 2);
}

int test_reorder(void)
{
    g_test_failures = 0;

    test_hand_reorder_keeps_selection();
    test_joker_reorder_confirm_and_cancel();
    test_blueprint_and_brainstorm_neighbour_changes();
    test_consumables_and_hand_reorder();
    test_edge_slots_and_busy_refusal();
    test_reordered_jokers_save_roundtrip();

    if (g_test_failures == 0) printf("test_reorder: OK\n");
    return g_test_failures;
}
