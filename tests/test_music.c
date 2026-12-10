// tests/test_music.c — background music selection and speed, checked against vanilla's
// modulate_sound() priority chain (booster sparkles/meteors/pack > shop > boss blind > music1)
// with an expected table written here, independent of core/flow.c.

#include "tests.h"
#include <math.h>
#include "../src/core/flow.h"

// vanilla music1..music5 as the port's track ids
enum { M1 = FLOW_TRACK_MENU, M2 = FLOW_TRACK_ARCANA, M3 = FLOW_TRACK_CELESTIAL, M4 = FLOW_TRACK_SHOP, M5 = FLOW_TRACK_BOSS };

// What exists in the game at each (stage, sub_stage): a shop area, an open pack and its kind. Boss is separate.
struct Scene { int stage, sub_stage; bool shop; bool pack; };

static const struct Scene SCENES[] = {
    { GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT,            false, false },
    { GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND,          false, false },
    { GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON,                false, false },
    { GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON_END,            false, false },
    { GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_LOST_END,           false, false },
    { GAME_STAGE_SHOP,   GAME_SUBSTAGE_SHOP_MAIN,                 true,  false },
    { GAME_STAGE_SHOP,   GAME_SUBSTAGE_SHOP_BOOSTER_HAND,         true,  true  },
    { GAME_STAGE_SHOP,   GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND,      true,  true  },
};

// Vanilla priority chain: pack (celestial -> music3, any other -> music2), shop -> music4, boss -> music5, else music1.
static int expected_track(const struct Scene *s, int booster_type, bool boss_active)
{
    if (s->pack) return booster_type == BOOSTER_PACK_TYPE_CELESTIAL ? 3 : 1;   // indexes: 0 m1, 1 m2, 2 m3, 3 m4, 4 m5
    if (s->shop) return 3 + 0;
    if (boss_active) return 4;
    return 0;
}

static int expected_id(const struct Scene *s, int booster_type, bool boss_active)
{
    static const int ids[5] = { M1, M2, M3, M4, M5 };
    int e = expected_track(s, booster_type, boss_active);
    // celestial maps to music3 = ids[2], other packs to music2 = ids[1], shop music4 = ids[3]
    if (s->pack) return booster_type == BOOSTER_PACK_TYPE_CELESTIAL ? ids[2] : ids[1];
    if (s->shop) return ids[3];
    return ids[e];
}

static void test_track_ids_match_audio_enum(void)
{
    TEST_ASSERT_EQ_INT(M1, 0);
    TEST_ASSERT_EQ_INT(M2, 1);
    TEST_ASSERT_EQ_INT(M3, 2);
    TEST_ASSERT_EQ_INT(M4, 3);
    TEST_ASSERT_EQ_INT(M5, 4);
}

// every (stage, sub_stage, booster type, boss flag) combination; the boss flag only counts in a round
static void test_track_table_exhaustive(void)
{
    int combos = 0;
    for (size_t i = 0; i < sizeof(SCENES) / sizeof(SCENES[0]); i++)
    {
        for (int type = 0; type < BOOSTER_PACK_TYPE_COUNT; type++)
        {
            for (int boss = 0; boss < 2; boss++)
            {
                const struct Scene *s = &SCENES[i];
                // port passes boss_round only while stage == INGAME (game_update_music)
                bool boss_active = boss && s->stage == GAME_STAGE_INGAME;
                TEST_CASE();
                TEST_ASSERT_EQ_INT(flow_music_track(s->stage, s->sub_stage, type, boss_active), expected_id(s, type, boss_active));
                combos++;
            }
        }
    }
    TEST_ASSERT_EQ_INT(combos, 8 * BOOSTER_PACK_TYPE_COUNT * 2);
}

// boss_round = true must not leak outside a round: the shop and packs outrank the boss, blind select ignores it
static void test_boss_flag_outranked(void)
{
    for (size_t i = 0; i < sizeof(SCENES) / sizeof(SCENES[0]); i++)
    {
        const struct Scene *s = &SCENES[i];
        for (int type = 0; type < BOOSTER_PACK_TYPE_COUNT; type++)
        {
            bool boss_active = s->stage == GAME_STAGE_INGAME;
            TEST_ASSERT_EQ_INT(flow_music_track(s->stage, s->sub_stage, type, true), expected_id(s, type, boss_active));
        }
    }
    TEST_ASSERT_EQ_INT(flow_music_track(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN, 0, true), M4);
    TEST_ASSERT_EQ_INT(flow_music_track(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_BOOSTER_HAND, BOOSTER_PACK_TYPE_CELESTIAL, true), M3);
}

// deck / run info overlays leave the current track alone in every stage and for every flag
static void test_overlays_keep(void)
{
    int sub[2] = { GAME_SUBSTAGE_DECK_INFO, GAME_SUBSTAGE_RUN_INFO };
    for (int stage = GAME_STAGE_BLINDS; stage <= GAME_STAGE_SHOP; stage++)
    {
        for (int k = 0; k < 2; k++)
        {
            for (int type = 0; type < BOOSTER_PACK_TYPE_COUNT; type++)
            {
                for (int boss = 0; boss < 2; boss++)
                {
                    TEST_ASSERT_EQ_INT(flow_music_track(stage, sub[k], type, boss), FLOW_TRACK_KEEP);
                }
            }
        }
    }
}

// one full ante as the player walks it: [stage, sub_stage, pack type, boss round] -> track
struct Step { const char *what; int stage, sub_stage, type; bool boss; int track; };

static void test_ante_transitions(void)
{
    static const struct Step ANTE[] = {
        { "title / blind select",        GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT,       0, false, M1 },
        { "small blind round",           GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND,     0, false, M1 },
        { "small blind cash-out",        GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON,           0, false, M1 },
        { "shop",                        GAME_STAGE_SHOP,   GAME_SUBSTAGE_SHOP_MAIN,            0, false, M4 },
        { "open Arcana pack",            GAME_STAGE_SHOP,   GAME_SUBSTAGE_SHOP_BOOSTER_HAND,    BOOSTER_PACK_TYPE_ARCANA, false, M2 },
        { "back in shop",                GAME_STAGE_SHOP,   GAME_SUBSTAGE_SHOP_MAIN,            0, false, M4 },
        { "open Celestial pack",         GAME_STAGE_SHOP,   GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND, BOOSTER_PACK_TYPE_CELESTIAL, false, M3 },
        { "open Buffoon pack",           GAME_STAGE_SHOP,   GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND, BOOSTER_PACK_TYPE_BUFFOON, false, M2 },
        { "open Standard pack",          GAME_STAGE_SHOP,   GAME_SUBSTAGE_SHOP_BOOSTER_HAND,    BOOSTER_PACK_TYPE_STANDARD, false, M2 },
        { "open Spectral pack",          GAME_STAGE_SHOP,   GAME_SUBSTAGE_SHOP_BOOSTER_HAND,    BOOSTER_PACK_TYPE_SPECTRAL, false, M2 },
        { "shop again",                  GAME_STAGE_SHOP,   GAME_SUBSTAGE_SHOP_MAIN,            0, false, M4 },
        { "large blind select",          GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT,       0, false, M1 },
        { "large blind round",           GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND,     0, false, M1 },
        { "large blind shop",            GAME_STAGE_SHOP,   GAME_SUBSTAGE_SHOP_MAIN,            0, false, M4 },
        { "boss select",                 GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT,       0, false, M1 },
        { "boss round",                  GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND,     0, true,  M5 },
        { "boss round, deck overlay",    GAME_STAGE_INGAME, GAME_SUBSTAGE_DECK_INFO,            0, true,  FLOW_TRACK_KEEP },
        { "boss cash-out (blind still active)", GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON,    0, true,  M5 },
        { "boss cash-out end",           GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON_END,       0, true,  M5 },
        { "shop after boss",             GAME_STAGE_SHOP,   GAME_SUBSTAGE_SHOP_MAIN,            0, false, M4 },
        { "next ante blind select",      GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT,       0, false, M1 },
        { "game over on a boss",         GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_LOST_END,      0, true,  M5 },
        { "game over on a small blind",  GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_LOST_END,      0, false, M1 },
    };

    int current = FLOW_TRACK_KEEP;      // what audio is playing after applying each step (KEEP leaves it)
    for (size_t i = 0; i < sizeof(ANTE) / sizeof(ANTE[0]); i++)
    {
        const struct Step *s = &ANTE[i];
        TEST_CASE();
        int track = flow_music_track(s->stage, s->sub_stage, s->type, s->boss);
        TEST_ASSERT_EQ_INT(track, s->track);
        if (track != FLOW_TRACK_KEEP) current = track;
    }
    TEST_ASSERT_EQ_INT(current, M1);
}

static void test_speed(void)
{
    TEST_ASSERT_EQ_DBL(MIX_BGM_BASE_SPEED, 0.7, 1e-6);
    TEST_ASSERT_EQ_DBL(flow_music_speed(false), 0.7, 1e-6);
    TEST_ASSERT_EQ_DBL(flow_music_speed(true), 0.35, 1e-6);
    TEST_ASSERT_EQ_DBL(flow_music_pitch_target(false), 1.0, 0.0);
    TEST_ASSERT_EQ_DBL(flow_music_pitch_target(true), 0.5, 0.0);

    // speed per scene: 0.35 only on the game-over screen, 0.7 everywhere else
    for (size_t i = 0; i < sizeof(SCENES) / sizeof(SCENES[0]); i++)
    {
        const struct Scene *s = &SCENES[i];
        bool over = s->stage == GAME_STAGE_INGAME && s->sub_stage == GAME_SUBSTAGE_INGAME_LOST_END;
        TEST_ASSERT(flow_music_game_over(s->stage, s->sub_stage) == over);
        TEST_ASSERT_EQ_DBL(flow_music_speed(flow_music_game_over(s->stage, s->sub_stage)), over ? 0.35 : 0.7, 1e-6);
    }
    TEST_ASSERT(!flow_music_game_over(GAME_STAGE_SHOP, GAME_SUBSTAGE_INGAME_LOST_END));
}

static void test_pitch_step(void)
{
    // vanilla: PITCH_MOD = PITCH_MOD*(1-dt) + dt*target
    TEST_ASSERT_EQ_DBL(flow_music_pitch_step(1.0f, 0.5f, 0.0f), 1.0, 1e-6);
    TEST_ASSERT_EQ_DBL(flow_music_pitch_step(1.0f, 0.5f, 1.0f), 0.5, 1e-6);
    TEST_ASSERT_EQ_DBL(flow_music_pitch_step(1.0f, 0.5f, 0.25f), 0.875, 1e-6);
    TEST_ASSERT_EQ_DBL(flow_music_pitch_step(0.5f, 1.0f, 0.5f), 0.75, 1e-6);
    TEST_ASSERT_EQ_DBL(flow_music_pitch_step(0.7f, 0.7f, 0.016f), 0.7, 1e-6);
    // dt outside [0, 1] (a stalled frame, a negative clock hiccup) never overshoots the target
    TEST_ASSERT_EQ_DBL(flow_music_pitch_step(1.0f, 0.5f, 7.0f), 0.5, 1e-6);
    TEST_ASSERT_EQ_DBL(flow_music_pitch_step(1.0f, 0.5f, -3.0f), 1.0, 1e-6);

    // 60 fps slew into game over: monotone, never below the target, ~63% of the way after one second
    float p = 1.0f;
    float prev = p;
    for (int frame = 0; frame < 60; frame++)
    {
        p = flow_music_pitch_step(p, FLOW_PITCH_GAME_OVER, 1.0f / 60.0f);
        TEST_ASSERT(p <= prev && p >= FLOW_PITCH_GAME_OVER);
        prev = p;
    }
    TEST_ASSERT_EQ_DBL(p, 0.5 + 0.5 * pow(1.0 - 1.0 / 60.0, 60), 1e-4);
    for (int frame = 0; frame < 60 * 20; frame++) p = flow_music_pitch_step(p, FLOW_PITCH_GAME_OVER, 1.0f / 60.0f);
    TEST_ASSERT_EQ_DBL(p, 0.5, 1e-3);
    for (int frame = 0; frame < 60 * 20; frame++) p = flow_music_pitch_step(p, FLOW_PITCH_NORMAL, 1.0f / 60.0f);
    TEST_ASSERT_EQ_DBL(p, 1.0, 1e-3);
}

int test_music(void)
{
    g_test_failures = 0;

    test_track_ids_match_audio_enum();
    test_track_table_exhaustive();
    test_boss_flag_outranked();
    test_overlays_keep();
    test_ante_transitions();
    test_speed();
    test_pitch_step();

    if (g_test_failures == 0) printf("test_music: OK\n");
    return g_test_failures;
}
