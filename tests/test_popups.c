// tests/test_popups.c — popup queueing, non-overlap layout, and joker status popups.

#include "tests.h"
#include "../src/global.h"
#include <math.h>
#include <string.h>

static bool has_active_popup(const char *text, int type)
{
    for (int i = 0; i < SCORE_POPUP_COUNT; i++)
    {
        if (g_game_state.score_number[i].show_score_number &&
            strcmp(g_game_state.score_number[i].text, text) == 0 &&
            (type < 0 || g_game_state.score_number[i].score_number_type == type))
        {
            return true;
        }
    }
    return false;
}

static int count_active_popups(void)
{
    int n = 0;
    for (int i = 0; i < SCORE_POPUP_COUNT; i++)
    {
        if (g_game_state.score_number[i].show_score_number) n++;
    }
    return n;
}

static void reset_popup_env(void)
{
    memset(&g_game_state, 0, sizeof(g_game_state));
    event_init();
    automated_event_clear();
    game_new_run(DECK_RED, STAKE_WHITE, "POPUPTST");
    event_clear_popups();
}

static void test_queue_5_simultaneous_popups(void)
{
    TEST_CASE();
    reset_popup_env();

    // Add 5 simultaneous popups with duration 3
    event_add_show_text(0, EVENT_CARD_LOCATION_JOKER, SCORE_NUMBER_TEXT_RED, "P1", 3);
    event_add_show_text(0, EVENT_CARD_LOCATION_JOKER, SCORE_NUMBER_TEXT_RED, "P2", 3);
    event_add_show_text(0, EVENT_CARD_LOCATION_JOKER, SCORE_NUMBER_TEXT_RED, "P3", 3);
    event_add_show_text(0, EVENT_CARD_LOCATION_JOKER, SCORE_NUMBER_TEXT_RED, "P4", 3);
    event_add_show_text(0, EVENT_CARD_LOCATION_JOKER, SCORE_NUMBER_TEXT_RED, "P5", 3);

    TEST_ASSERT_EQ_INT(count_active_popups(), 4);
    TEST_ASSERT_EQ_INT(event_popup_queue_count(), 1);
    TEST_ASSERT(has_active_popup("P1", SCORE_NUMBER_TEXT_RED));
    TEST_ASSERT(has_active_popup("P4", SCORE_NUMBER_TEXT_RED));
    TEST_ASSERT(!has_active_popup("P5", SCORE_NUMBER_TEXT_RED));

    // Advance 4 frames so P1..P4 finish (current_time == duration == 3)
    for (int f = 0; f < 4; f++) event_run();

    // P5 must have been dequeued and is now active (not dropped!)
    TEST_ASSERT_EQ_INT(event_popup_queue_count(), 0);
    TEST_ASSERT(has_active_popup("P5", SCORE_NUMBER_TEXT_RED));

    // Advance until P5 finishes
    for (int f = 0; f < 5; f++) event_run();
    TEST_ASSERT_EQ_INT(count_active_popups(), 0);
}

static void test_layout_no_overlap(void)
{
    TEST_CASE();
    // 4 neighbouring popups that would overlap horizontally by a few px
    float x[4] = { 200.0f, 230.0f, 260.0f, 290.0f };
    float y[4] = { 100.0f, 100.0f, 100.0f, 100.0f };
    float w[4] = {  80.0f,  80.0f,  80.0f,  80.0f };
    float h[4] = {  24.0f,  24.0f,  24.0f,  24.0f };
    float gap = 2.0f;

    popup_layout_boxes(x, y, w, h, 4, 100.0f, 478.0f, 2.0f, 268.0f, gap);

    for (int i = 0; i < 4; i++)
    {
        TEST_ASSERT(x[i] - w[i] * 0.5f >= 100.0f - 0.01f);
        TEST_ASSERT(x[i] + w[i] * 0.5f <= 478.0f + 0.01f);
        TEST_ASSERT(y[i] - h[i] * 0.5f >= 2.0f - 0.01f);
        TEST_ASSERT(y[i] + h[i] * 0.5f <= 268.0f + 0.01f);
        for (int j = i + 1; j < 4; j++)
        {
            bool ox = fabsf(x[i] - x[j]) < (w[i] + w[j]) * 0.5f + gap - 0.01f;
            bool oy = fabsf(y[i] - y[j]) < (h[i] + h[j]) * 0.5f + gap - 0.01f;
            TEST_ASSERT(!(ox && oy));
        }
    }
}

static void test_canio_and_glass_joker_popups(void)
{
    TEST_CASE();
    reset_popup_env();
    game_add_new_joker(JOKER_TYPE_CANIO);
    game_add_new_joker(JOKER_TYPE_GLASS_JOKER);
    event_clear_popups();

    struct Card face_glass;
    memset(&face_glass, 0, sizeof(face_glass));
    face_glass.rank = CARD_RANK_KING;
    face_glass.suit = CARD_SUIT_HEARTS;
    face_glass.enhancement = CARD_ENHANCEMENT_GLASS;

    game_notify_card_destroyed(&face_glass);
    TEST_ASSERT(has_active_popup("X2 Mult", SCORE_NUMBER_TEXT_RED));
    TEST_ASSERT(has_active_popup("X1.75 Mult", SCORE_NUMBER_TEXT_RED));
}

static void test_chicot_popup(void)
{
    TEST_CASE();
    reset_popup_env();
    game_add_new_joker(JOKER_TYPE_CHICOT);
    g_game_state.blind = 2; // Boss Blind
    g_game_state.ante = 1;
    event_clear_popups();

    game_start_ingame();
    TEST_ASSERT(g_game_state.blind_state.disabled);
    TEST_ASSERT(has_active_popup("Boss Disabled!", SCORE_NUMBER_TEXT_FILTER));
}

static void test_perkeo_popup(void)
{
    TEST_CASE();
    reset_popup_env();
    game_add_new_joker(JOKER_TYPE_PARKEO);
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_FOOL;
    g_game_state.previous_stage = GAME_STAGE_SHOP;
    event_clear_popups();

    game_go_to_next_blind();
    TEST_ASSERT_EQ_INT(g_game_state.consumables.item_count, 2);
    TEST_ASSERT(has_active_popup("Duplicated!", SCORE_NUMBER_TEXT_FILTER));
}

static void test_throwback_popup(void)
{
    TEST_CASE();
    reset_popup_env();
    game_add_new_joker(JOKER_TYPE_THROWBACK);
    g_game_state.stage = GAME_STAGE_BLINDS;
    g_game_state.blind = 0;
    g_game_state.skips = 0;
    event_clear_popups();

    TEST_ASSERT(game_skip_blind());
    TEST_ASSERT(has_active_popup("X1.25 Mult", SCORE_NUMBER_TEXT_RED));
}

static void test_red_card_popup(void)
{
    TEST_CASE();
    reset_popup_env();
    game_add_new_joker(JOKER_TYPE_RED_CARD);
    g_game_state.shop.opened_booster.size = BOOSTER_PACK_SIZE_NORMAL;
    g_game_state.shop.booster_total_items = 3;
    g_game_state.shop.booster_item_count = 3; // 0 picked -> skipped
    event_clear_popups();

    game_finish_booster_pack();
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[0].param1, 3);
    TEST_ASSERT(has_active_popup("+3 Mult", SCORE_NUMBER_TEXT_RED));

    // If all items were picked, Red Card must NOT trigger
    event_clear_popups();
    g_game_state.shop.opened_booster.size = BOOSTER_PACK_SIZE_NORMAL;
    g_game_state.shop.booster_total_items = 3;
    g_game_state.shop.booster_item_count = 2; // 1 picked -> not skipped
    game_finish_booster_pack();
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[0].param1, 3);
    TEST_ASSERT(!has_active_popup("+3 Mult", SCORE_NUMBER_TEXT_RED));
}

static void test_flash_card_popup(void)
{
    TEST_CASE();
    reset_popup_env();
    game_add_new_joker(JOKER_TYPE_FLASH_CARD);
    g_game_state.wealth = 100;
    g_game_state.stage = GAME_STAGE_SHOP;
    event_clear_popups();

    game_shop_reroll();
    TEST_ASSERT(has_active_popup("+2 Mult", SCORE_NUMBER_TEXT_RED));

    event_clear_popups();
    game_shop_reroll();
    TEST_ASSERT(has_active_popup("+4 Mult", SCORE_NUMBER_TEXT_RED));
}

static void test_hologram_popup(void)
{
    TEST_CASE();
    reset_popup_env();
    game_add_new_joker(JOKER_TYPE_HOLOGRAM);
    event_clear_popups();

    game_notify_cards_added(1);
    TEST_ASSERT(has_active_popup("X1.25 Mult", SCORE_NUMBER_TEXT_RED));
}

static void test_yorick_popups(void)
{
    TEST_CASE();
    reset_popup_env();
    game_add_new_joker(JOKER_TYPE_YORICK);
    g_game_state.stage = GAME_STAGE_INGAME;
    g_game_state.current_discards = 5;
    game_start_ingame();
    // Run automated events until initial hand is drawn
    for (int f = 0; f < 300; f++)
    {
        automated_event_run();
        event_run();
    }
    event_clear_popups();

    // Discard 1 card -> Yorick param2 goes 23 -> 22 and shows "22 Remaining"
    TEST_ASSERT(g_game_state.hand.card_count > 0);
    g_game_state.hand.cards[0]->selected = true;
    g_game_state.selected_cards_count = 1;
    game_discard_selected_cards();
    bool saw_remaining = false;
    for (int f = 0; f < 100; f++)
    {
        automated_event_run();
        if (has_active_popup("22 Remaining", SCORE_NUMBER_TEXT_FILTER)) saw_remaining = true;
        event_run();
    }
    TEST_ASSERT(saw_remaining);
}

int test_popups(void)
{
    g_test_failures = 0;
    test_queue_5_simultaneous_popups();
    test_layout_no_overlap();
    test_canio_and_glass_joker_popups();
    test_chicot_popup();
    test_perkeo_popup();
    test_throwback_popup();
    test_red_card_popup();
    test_flash_card_popup();
    test_hologram_popup();
    test_yorick_popups();
    return g_test_failures;
}
