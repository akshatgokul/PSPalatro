// tests/su_slots_test.c — runs the REAL src/save_utility.c on the host against a fake Saved Data
// Utility (in-memory memory stick) to prove the profile slots stay isolated, persist across a "reboot",
// fall back to legacy files per slot, and never leak a run between profiles.
//
// Build: mingw32-make -f Makefile su_slots_test.exe && ./su_slots_test.exe   (run from tests/)

#include "global.h"
#include "tests.h"

#include <direct.h>
#include <psputility.h>
#include <stdlib.h>

int g_test_failures = 0, g_test_assertions = 0, g_test_cases = 0;

void save_utility_test_reboot(void);

// ---- fake memory stick ------------------------------------------------------------------------
#define MAX_DIRS 8
static struct { bool used; char name[32]; uint8_t *data; unsigned size; } g_stick[MAX_DIRS];
static bool g_fail_writes = false;      // every AUTOSAVE / LISTSAVE fails (memory stick full / pulled)
static int g_dialog_calls = 0;
static SceUtilitySavedataParam *g_param;
static int g_status = PSP_UTILITY_DIALOG_NONE;

// Stand-ins for the objcopy-embedded ICON0 / PIC1 (start/end labels around 16 bytes each).
__asm__(".data\n"
        ".globl __binary_media_pspalatro_icon_png_start\n__binary_media_pspalatro_icon_png_start:\n.fill 16,1,0x41\n"
        ".globl __binary_media_pspalatro_icon_png_end\n__binary_media_pspalatro_icon_png_end:\n"
        ".globl __binary_media_pspalatro_pic_png_start\n__binary_media_pspalatro_pic_png_start:\n.fill 16,1,0x42\n"
        ".globl __binary_media_pspalatro_pic_png_end\n__binary_media_pspalatro_pic_png_end:\n.text\n");

void *g_last_frame_buffer;
int g_current_set_texture, g_current_filter;

int sceUtilityGetSystemParamInt(int id, int *value) { (void)id; *value = 1; return 0; }

static int find_dir(const char *name)
{
    for (int i = 0; i < MAX_DIRS; i++) if (g_stick[i].used && strcmp(g_stick[i].name, name) == 0) return i;
    return -1;
}

int sceUtilitySavedataInitStart(SceUtilitySavedataParam *p)
{
    g_param = p;
    g_dialog_calls++;
    int dir = find_dir(p->saveName);
    p->base.result = 0;
    if (p->mode == PSP_UTILITY_SAVEDATA_AUTOLOAD || p->mode == PSP_UTILITY_SAVEDATA_LISTLOAD)
    {
        if (dir < 0) p->base.result = (int)0x80110307;
        else
        {
            unsigned n = g_stick[dir].size < p->dataBufSize ? g_stick[dir].size : p->dataBufSize;
            memcpy(p->dataBuf, g_stick[dir].data, n);
            p->dataSize = n;
        }
    }
    else if (g_fail_writes) p->base.result = (int)0x80110303;
    else
    {
        if (dir < 0)
        {
            for (dir = 0; dir < MAX_DIRS && g_stick[dir].used; dir++) {}
            g_stick[dir].used = true;
            snprintf(g_stick[dir].name, sizeof(g_stick[dir].name), "%s", p->saveName);
        }
        free(g_stick[dir].data);
        g_stick[dir].data = (uint8_t *)malloc(p->dataSize);
        memcpy(g_stick[dir].data, p->dataBuf, p->dataSize);
        g_stick[dir].size = p->dataSize;
    }
    g_status = PSP_UTILITY_DIALOG_VISIBLE;
    return 0;
}
int sceUtilitySavedataGetStatus(void) { return g_status; }
int sceUtilitySavedataUpdate(int n) { (void)n; g_status = PSP_UTILITY_DIALOG_QUIT; return 0; }
int sceUtilitySavedataShutdownStart(void) { g_status = PSP_UTILITY_DIALOG_NONE; return 0; }

static void stick_wipe(void)
{
    for (int i = 0; i < MAX_DIRS; i++) { free(g_stick[i].data); memset(&g_stick[i], 0, sizeof(g_stick[i])); }
}

static unsigned stick_hash(const char *dir)
{
    int i = find_dir(dir);
    if (i < 0) return 0;
    unsigned h = 2166136261u;
    for (unsigned k = 0; k < g_stick[i].size; k++) h = (h ^ g_stick[i].data[k]) * 16777619u;
    return h ^ g_stick[i].size;
}

static bool exists(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f) fclose(f);
    return f != NULL;
}

static void write_text(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    fputs(text, f);
    fclose(f);
}

static void fresh_world(void)
{
    stick_wipe();
    g_fail_writes = false;
    const char *junk[] = { "slot.dat", "save.dat", "save1.dat", "save2.dat", "profile.dat", "profile1.dat",
                           "profile2.dat", "native.stale", "native1.stale", "native2.stale" };
    for (unsigned i = 0; i < sizeof(junk) / sizeof(junk[0]); i++) remove(junk[i]);
    save_utility_test_reboot();
    game_set_run_active(false);
}

static struct Profile prof(uint32_t runs, uint32_t wins, uint32_t best)
{
    struct Profile p;
    profile_init(&p);
    p.runs = runs; p.wins = wins; p.best_ante = best;
    return p;
}

// ---- tests ------------------------------------------------------------------------------------

static int test_slots_are_isolated(void)
{
    fresh_world();
    TEST_ASSERT_EQ_INT(save_utility_get_slot(), 0);
    struct Profile p, a = prof(5, 2, 7), b = prof(1, 0, 3);

    TEST_ASSERT(save_utility_save_profile(&a));
    unsigned p1_hash = stick_hash("0000");
    TEST_ASSERT(p1_hash != 0);
    TEST_ASSERT_EQ_INT(find_dir("0001"), -1);

    TEST_ASSERT(save_utility_set_slot(1));
    TEST_ASSERT_EQ_INT(save_utility_get_slot(), 1);
    TEST_ASSERT(!save_utility_load_profile(&p));            // P2 starts empty
    TEST_ASSERT_EQ_INT(p.runs, 0);
    TEST_ASSERT(!save_utility_has_run());
    TEST_ASSERT(save_utility_save_profile(&b));
    TEST_ASSERT(find_dir("0001") >= 0);
    TEST_ASSERT_EQ_INT(stick_hash("0000"), p1_hash);        // writing P2 never touches P1's bytes

    TEST_ASSERT(!save_utility_set_slot(1));                 // already active
    TEST_ASSERT(!save_utility_set_slot(3));
    TEST_ASSERT(!save_utility_set_slot(-1));
    TEST_ASSERT_EQ_INT(save_utility_get_slot(), 1);

    TEST_ASSERT(save_utility_set_slot(0));
    TEST_ASSERT(save_utility_load_profile(&p));
    TEST_ASSERT_EQ_INT(p.runs, 5); TEST_ASSERT_EQ_INT(p.wins, 2); TEST_ASSERT_EQ_INT(p.best_ante, 7);
    TEST_ASSERT(save_utility_set_slot(1));
    TEST_ASSERT(save_utility_load_profile(&p));
    TEST_ASSERT_EQ_INT(p.runs, 1); TEST_ASSERT_EQ_INT(p.best_ante, 3);
    TEST_ASSERT(save_utility_set_slot(2));
    TEST_ASSERT(!save_utility_load_profile(&p));
    return 0;
}

static int test_runs_do_not_leak_between_profiles(void)
{
    fresh_world();
    TEST_ASSERT(save_utility_set_slot(1));
    game_load_profile();
    game_new_run(DECK_RED, STAKE_WHITE, "SLOTONE");         // checkpoints into P2
    int ante = g_game_state.ante, wealth = g_game_state.wealth;
    TEST_ASSERT(game_has_save());
    TEST_ASSERT(find_dir("0001") >= 0);
    TEST_ASSERT_EQ_INT(find_dir("0000"), -1);
    TEST_ASSERT_EQ_INT(find_dir("0002"), -1);

    TEST_ASSERT(game_switch_profile(0));                    // run was active: must not follow us to P1
    TEST_ASSERT(!game_has_save());
    TEST_ASSERT_EQ_INT(game_autosave_on_exit(), FLOW_SNAP_NO);
    TEST_ASSERT_EQ_INT(find_dir("0000"), -1);               // HOME / sleep after switching wrote nothing to P1
    TEST_ASSERT(!game_continue_run());

    TEST_ASSERT(game_switch_profile(2));
    TEST_ASSERT(!game_has_save());
    TEST_ASSERT(game_switch_profile(1));
    TEST_ASSERT(game_has_save());
    g_game_state.ante = 99; g_game_state.wealth = -1;
    TEST_ASSERT(game_continue_run());                       // P2's own run comes back intact
    TEST_ASSERT_EQ_INT(g_game_state.ante, ante);
    TEST_ASSERT_EQ_INT(g_game_state.wealth, wealth);

    game_delete_save();                                     // finishing P2's run leaves the others alone
    TEST_ASSERT(!game_has_save());
    TEST_ASSERT(game_switch_profile(0));
    game_new_run(DECK_BLUE, STAKE_WHITE, "SLOTZERO");
    TEST_ASSERT(game_has_save());
    TEST_ASSERT(game_switch_profile(1));
    TEST_ASSERT(!game_has_save());
    return 0;
}

static int test_choice_survives_reboot(void)
{
    fresh_world();
    TEST_ASSERT(save_utility_set_slot(2));
    struct Profile a = prof(9, 4, 8);
    TEST_ASSERT(save_utility_save_profile(&a));
    save_utility_test_reboot();
    TEST_ASSERT_EQ_INT(save_utility_get_slot(), 2);
    struct Profile p;
    TEST_ASSERT(save_utility_load_profile(&p));
    TEST_ASSERT_EQ_INT(p.runs, 9);

    write_text("slot.dat", "7");                            // junk and missing slot.dat mean P1
    save_utility_test_reboot();
    TEST_ASSERT_EQ_INT(save_utility_get_slot(), 0);
    remove("slot.dat");
    save_utility_test_reboot();
    TEST_ASSERT_EQ_INT(save_utility_get_slot(), 0);
    write_text("slot.dat", "");
    save_utility_test_reboot();
    TEST_ASSERT_EQ_INT(save_utility_get_slot(), 0);
    return 0;
}

static int test_slot_info(void)
{
    fresh_world();
    struct Profile a = prof(5, 2, 7), b = prof(3, 1, 4);
    TEST_ASSERT(save_utility_save_profile(&a));
    TEST_ASSERT(save_utility_set_slot(1));
    game_load_profile();
    *game_get_profile() = b;                                // the game's own profile is what checkpoints persist
    TEST_ASSERT(save_utility_save_profile(&b));
    game_new_run(DECK_RED, STAKE_WHITE, "INFO");            // P2 has a run
    TEST_ASSERT(save_utility_set_slot(2));

    struct SaveSlotInfo i0, i1, i2;
    TEST_ASSERT(save_utility_slot_info(0, &i0));
    TEST_ASSERT(save_utility_slot_info(1, &i1));
    TEST_ASSERT(save_utility_slot_info(2, &i2));
    TEST_ASSERT(i0.used && !i0.has_run && i0.runs == 5 && i0.wins == 2 && i0.best_ante == 7);
    TEST_ASSERT(i1.used && i1.has_run && i1.runs == 3 && i1.wins == 1 && i1.best_ante == 4);
    TEST_ASSERT(!i2.used && !i2.has_run && i2.runs == 0);
    TEST_ASSERT_EQ_INT(save_utility_get_slot(), 2);         // peeking never switches
    TEST_ASSERT(!save_utility_slot_info(3, &i0));
    TEST_ASSERT(!save_utility_slot_info(0, NULL));
    return 0;
}

static int test_failed_native_write_falls_back_per_slot(void)
{
    fresh_world();
    TEST_ASSERT(save_utility_set_slot(2));
    g_fail_writes = true;
    struct Profile a = prof(4, 1, 6);
    TEST_ASSERT(save_utility_save_profile(&a));             // native fails -> legacy snapshot
    TEST_ASSERT(exists("profile2.dat"));
    TEST_ASSERT(exists("native2.stale"));
    TEST_ASSERT(!exists("profile.dat") && !exists("native.stale"));    // P1's files untouched
    TEST_ASSERT_EQ_INT(find_dir("0002"), -1);

    save_utility_test_reboot();                             // reboot with the memory stick still full
    g_fail_writes = false;
    TEST_ASSERT_EQ_INT(save_utility_get_slot(), 2);
    struct Profile p;
    TEST_ASSERT(save_utility_load_profile(&p));             // legacy snapshot migrated into native P3
    TEST_ASSERT_EQ_INT(p.runs, 4);
    TEST_ASSERT(find_dir("0002") >= 0);

    TEST_ASSERT(save_utility_save_profile(&p));             // a later native success removes the fallback files
    TEST_ASSERT(!exists("native2.stale"));
    TEST_ASSERT(!exists("profile2.dat"));
    TEST_ASSERT(!exists("save2.dat"));

    TEST_ASSERT(save_utility_set_slot(0));
    TEST_ASSERT(!save_utility_load_profile(&p));            // P1 never saw P3's data
    return 0;
}

static int test_legacy_import_belongs_to_p1(void)
{
    fresh_world();
    struct Profile a = prof(8, 3, 5);
    TEST_ASSERT(profile_save(&a, "profile.dat"));           // pre-profile-slot install
    save_utility_test_reboot();
    struct Profile p;
    TEST_ASSERT(save_utility_load_profile(&p));
    TEST_ASSERT_EQ_INT(p.runs, 8);
    TEST_ASSERT(find_dir("0000") >= 0);
    TEST_ASSERT(exists("profile.dat"));                     // legacy file left alone
    TEST_ASSERT(save_utility_set_slot(1));
    TEST_ASSERT(!save_utility_load_profile(&p));            // P2 does not inherit it
    TEST_ASSERT(save_utility_set_slot(2));
    TEST_ASSERT(!save_utility_load_profile(&p));
    return 0;
}

int main(void)
{
    char scratch[260];
    snprintf(scratch, sizeof(scratch), "%s\\pspalatro_slot_test", getenv("TEMP") ? getenv("TEMP") : ".");
    _mkdir(scratch);
    if (_chdir(scratch) != 0) { printf("cannot enter %s\n", scratch); return 2; }

    int (*cases[])(void) = { test_slots_are_isolated, test_runs_do_not_leak_between_profiles, test_choice_survives_reboot,
                             test_slot_info, test_failed_native_write_falls_back_per_slot, test_legacy_import_belongs_to_p1 };
    const char *names[] = { "slots_are_isolated", "runs_do_not_leak", "choice_survives_reboot", "slot_info",
                            "native_fail_fallback_per_slot", "legacy_import_belongs_to_p1" };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
    {
        int before = g_test_failures;
        cases[i]();
        g_test_cases++;
        printf("%-34s %s\n", names[i], g_test_failures == before ? "PASS" : "FAIL");
    }
    fresh_world();
    printf("su_slots_test: cases=%d assertions=%d failures=%d\n", g_test_cases, g_test_assertions, g_test_failures);
    return g_test_failures != 0;
}
