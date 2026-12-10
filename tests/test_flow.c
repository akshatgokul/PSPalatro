// tests/test_flow.c — menu/save/audio decisions, seed text, settings.ini editing, profile.dat.

#include "tests.h"
#include <stdlib.h>
#include "../src/core/flow.h"
#include "../src/core/profile.h"
#include "../src/core/save.h"
#include "../src/core/stakes.h"
#include "../src/core/decks.h"

static void test_music(void)
{
    TEST_ASSERT_EQ_INT(flow_music_track(GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT, 0, true), FLOW_TRACK_MENU);
    TEST_ASSERT_EQ_INT(flow_music_track(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND, 0, false), FLOW_TRACK_MENU);
    TEST_ASSERT_EQ_INT(flow_music_track(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND, 0, true), FLOW_TRACK_BOSS);
    TEST_ASSERT_EQ_INT(flow_music_track(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON, 0, true), FLOW_TRACK_BOSS);
    TEST_ASSERT_EQ_INT(flow_music_track(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN, 0, false), FLOW_TRACK_SHOP);
    TEST_ASSERT_EQ_INT(flow_music_track(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_BOOSTER_HAND, BOOSTER_PACK_TYPE_ARCANA, false), FLOW_TRACK_ARCANA);
    TEST_ASSERT_EQ_INT(flow_music_track(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_BOOSTER_HAND, BOOSTER_PACK_TYPE_SPECTRAL, false), FLOW_TRACK_ARCANA);
    TEST_ASSERT_EQ_INT(flow_music_track(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND, BOOSTER_PACK_TYPE_CELESTIAL, false), FLOW_TRACK_CELESTIAL);
    TEST_ASSERT_EQ_INT(flow_music_track(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND, BOOSTER_PACK_TYPE_BUFFOON, false), FLOW_TRACK_ARCANA);
    TEST_ASSERT_EQ_INT(flow_music_track(GAME_STAGE_SHOP, GAME_SUBSTAGE_DECK_INFO, 0, false), FLOW_TRACK_KEEP);
    TEST_ASSERT_EQ_INT(flow_music_track(GAME_STAGE_INGAME, GAME_SUBSTAGE_RUN_INFO, 0, true), FLOW_TRACK_KEEP);
}

static void test_snapshot_and_nav(void)
{
    // stable points are Blind Select (stage start) and, while no event runs, pick-hand and the main shop
    TEST_ASSERT(flow_can_snapshot(GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT, false));
    TEST_ASSERT(flow_can_snapshot(GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT, true));       // stage start stays lossless mid-event
    TEST_ASSERT(!flow_can_snapshot(GAME_STAGE_BLINDS, GAME_SUBSTAGE_DECK_INFO, false));
    TEST_ASSERT(flow_can_snapshot(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND, false));
    TEST_ASSERT(!flow_can_snapshot(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND, true));
    TEST_ASSERT_EQ_INT(flow_snapshot(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND, true), FLOW_SNAP_WAIT);
    TEST_ASSERT(flow_can_snapshot(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN, false));
    TEST_ASSERT(!flow_can_snapshot(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN, true));
    TEST_ASSERT(!flow_can_snapshot(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_BOOSTER_HAND, false));    // open pack: not stable
    TEST_ASSERT(!flow_can_snapshot(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND, false));
    TEST_ASSERT(!flow_can_snapshot(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON, false));         // cash-out panel
    TEST_ASSERT(!flow_can_snapshot(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_LOST_END, false));
    TEST_ASSERT(!flow_can_snapshot(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON_END, false));
    TEST_ASSERT(!flow_can_snapshot(GAME_STAGE_INGAME, GAME_SUBSTAGE_DECK_INFO, false));
    TEST_ASSERT_EQ_INT(flow_snapshot(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON, true), FLOW_SNAP_NO);   // never retry
    TEST_ASSERT(!flow_snapshot_is_live(GAME_STAGE_BLINDS));
    TEST_ASSERT(flow_snapshot_is_live(GAME_STAGE_INGAME) && flow_snapshot_is_live(GAME_STAGE_SHOP));
    TEST_ASSERT(!flow_busy(-1, 0, 0));
    TEST_ASSERT(flow_busy(0, 0, 0) && flow_busy(-1, 1, 0) && flow_busy(-1, 0, 3));

    TEST_ASSERT_EQ_INT(flow_wrap(0, -1, DECK_TYPE_COUNT), DECK_TYPE_COUNT - 1);
    TEST_ASSERT_EQ_INT(flow_wrap(DECK_TYPE_COUNT - 1, 1, DECK_TYPE_COUNT), 0);
    TEST_ASSERT_EQ_INT(flow_wrap(3, 0, 5), 3);
    TEST_ASSERT_EQ_INT(flow_wrap(2, -7, 5), 0);
    TEST_ASSERT_EQ_INT(flow_wrap(2, 1, 0), 0);

    TEST_ASSERT_EQ_INT(flow_max_stake(true, 0), STAKE_COUNT - 1);
    TEST_ASSERT_EQ_INT(flow_max_stake(false, 0), 0);
    TEST_ASSERT_EQ_INT(flow_max_stake(false, 3), 3);
    TEST_ASSERT_EQ_INT(flow_max_stake(false, 99), STAKE_COUNT - 1);
    TEST_ASSERT_EQ_INT(flow_max_stake(false, -4), 0);
}

static void test_seed(void)
{
    char seed[FLOW_SEED_MAX + 1] = "";
    TEST_ASSERT(!flow_seed_valid(seed));
    TEST_ASSERT(flow_seed_append(seed, 'G'));
    TEST_ASSERT(flow_seed_append(seed, '5'));
    TEST_ASSERT(!flow_seed_append(seed, 'a'));      // lower case is not on the grid
    TEST_ASSERT(!flow_seed_append(seed, '-'));
    TEST_ASSERT_STR_EQ(seed, "G5");
    TEST_ASSERT(flow_seed_valid(seed));
    flow_seed_backspace(seed);
    TEST_ASSERT_STR_EQ(seed, "G");
    flow_seed_backspace(seed);
    flow_seed_backspace(seed);                      // empty stays empty
    TEST_ASSERT_STR_EQ(seed, "");

    for (int i = 0; i < FLOW_SEED_MAX; i++) TEST_ASSERT(flow_seed_append(seed, 'Z'));
    TEST_ASSERT(!flow_seed_append(seed, 'Z'));      // full
    TEST_ASSERT(flow_seed_valid(seed));
    TEST_ASSERT(!flow_seed_valid("TOOLONGSEED"));
    TEST_ASSERT(!flow_seed_valid("lower"));

    char a[FLOW_SEED_MAX + 1], b[FLOW_SEED_MAX + 1], c[FLOW_SEED_MAX + 1];
    flow_seed_random(12345u, a);
    flow_seed_random(12345u, b);
    flow_seed_random(12346u, c);
    TEST_ASSERT_STR_EQ(a, b);                       // same entropy, same seed
    TEST_ASSERT(strcmp(a, c) != 0);
    TEST_ASSERT(flow_seed_valid(a) && strlen(a) == FLOW_SEED_MAX);
    for (uint32_t e = 0; e < 200; e++)
    {
        flow_seed_random(e * 2654435761u, a);
        TEST_ASSERT(flow_seed_valid(a));
    }
}

static void check_ini(const char *in, const char *key, const char *value, const char *expected)
{
    char out[256];
    size_t n = flow_ini_set(in, strlen(in), key, value, out, sizeof(out));
    out[n] = '\0';
    TEST_ASSERT(n > 0);
    TEST_ASSERT_STR_EQ(out, expected);
}

static void test_ini(void)
{
    check_ini("speed = 2\naudio = true\n", "speed", "4", "speed = 4\naudio = true\n");
    check_ini("audio = true\nspeed = 2", "speed", "5", "audio = true\nspeed = 5\n");               // no trailing newline
    check_ini("audio = true\n", "overclock", "false", "audio = true\noverclock = false\n");        // appended
    check_ini("audio = true", "overclock", "true", "audio = true\noverclock = true\n");            // newline added first
    check_ini("speed=2\r\naudio = true\r\n", "speed", "3", "speed = 3\naudio = true\r\n");         // other lines byte for byte
    check_ini("speed = 1\nspeed = 2\n", "speed", "3", "speed = 3\n");                              // duplicates collapse
    check_ini("speed_extra = 1\n", "speed", "2", "speed_extra = 1\nspeed = 2\n");                  // key prefix is not a match
    check_ini("", "speed", "2", "speed = 2\n");

    char tiny[8];
    TEST_ASSERT_EQ_INT((int)flow_ini_set("a = 1\n", 6, "speed", "2", tiny, sizeof(tiny)), 0);      // overflow reported
}

static void test_profile(void)
{
    struct Profile p;
    profile_init(&p);
    TEST_ASSERT_EQ_INT(p.runs, 0);
    profile_record_run(&p, false, 3, STAKE_WHITE);
    TEST_ASSERT_EQ_INT(p.runs, 1);
    TEST_ASSERT_EQ_INT(p.wins, 0);
    TEST_ASSERT_EQ_INT(p.best_ante, 3);
    TEST_ASSERT_EQ_INT(p.stake_unlocked, STAKE_WHITE);
    profile_record_run(&p, true, 8, STAKE_WHITE);
    TEST_ASSERT_EQ_INT(p.wins, 1);
    TEST_ASSERT_EQ_INT(p.stake_unlocked, STAKE_RED);
    profile_record_run(&p, true, 8, STAKE_WHITE);       // replaying a lower stake never lowers the unlock
    TEST_ASSERT_EQ_INT(p.stake_unlocked, STAKE_RED);
    profile_record_run(&p, true, 11, STAKE_GOLD);       // top stake: capped
    TEST_ASSERT_EQ_INT(p.stake_unlocked, STAKE_GOLD);
    TEST_ASSERT_EQ_INT(p.best_ante, 11);

    profile_note_ante(&p, 15);                          // Endless run past an already counted win
    TEST_ASSERT_EQ_INT(p.best_ante, 15);
    TEST_ASSERT_EQ_INT(p.runs, 4);
    profile_note_ante(&p, 2);
    TEST_ASSERT_EQ_INT(p.best_ante, 15);
    p.best_ante = 11;

    uint8_t buf[PROFILE_FILE_SIZE];
    struct Profile q;
    TEST_ASSERT(profile_serialize(&p, buf, sizeof(buf)));
    TEST_ASSERT(profile_deserialize(&q, buf, sizeof(buf)));
    TEST_ASSERT_EQ_INT(q.runs, 4);
    TEST_ASSERT_EQ_INT(q.wins, 3);
    TEST_ASSERT_EQ_INT(q.best_ante, 11);
    TEST_ASSERT_EQ_INT(q.stake_unlocked, STAKE_GOLD);

    buf[13] ^= 0x40;                                    // payload bit flip -> checksum
    TEST_ASSERT(!profile_deserialize(&q, buf, sizeof(buf)));
    buf[13] ^= 0x40;
    buf[0] = 'X';
    TEST_ASSERT(!profile_deserialize(&q, buf, sizeof(buf)));
    TEST_ASSERT(!profile_deserialize(&q, buf, 7));
    TEST_ASSERT(!profile_serialize(&p, buf, 7));

    const char *path = "tests_profile_tmp.dat";
    TEST_ASSERT(profile_save(&p, path));
    profile_init(&q);
    TEST_ASSERT(profile_load(&q, path));
    TEST_ASSERT_EQ_INT(q.wins, 3);
    {
        FILE *f = fopen(path, "ab");                    // trailing garbage -> invalid, profile reset
        fputc(0, f);
        fclose(f);
    }
    q.runs = 99;
    TEST_ASSERT(!profile_load(&q, path));
    TEST_ASSERT_EQ_INT(q.runs, 0);
    remove(path);
    TEST_ASSERT(!profile_load(&q, path));               // missing file
}

int test_flow(void)
{
    g_test_failures = 0;

    test_music();
    test_snapshot_and_nav();
    test_seed();
    test_ini();
    test_profile();

    if (g_test_failures == 0) printf("test_flow: OK\n");
    return g_test_failures;
}
