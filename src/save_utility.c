// save_utility.c — native PSP savedata implementation (sceUtilitySavedata).
//
// Stores profile + run checkpoint in a single checksummed container (core/save_pack.h)
// under ms0:/PSP/SAVEDATA/PSPALATRO0000/SAVE.BIN so saves appear in the XMB Save Data
// menu with PSPalatro's ICON0 and PIC1 artwork and dynamic SFO metadata.
//
// Checkpoints, Continue, and profile writes use silent AUTOSAVE/AUTOLOAD modes.
// Manual slot dialogs use LISTSAVE/LISTLOAD with a dedicated GU draw list, VBlank
// swaps, GU state restoration, and the save-safe audio dialog hook.

#include <malloc.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspgum.h>
#include <pspkernel.h>
#include <psputility.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/profile.h"
#include "core/save.h"
#include "core/save_pack.h"
#include "global.h"
#include "save_utility.h"

#define SAVE_UTILITY_GAME_NAME          "PSPALATRO"
#define SAVE_UTILITY_AUTOSAVE_SLOT      "0000"
#define SAVE_UTILITY_FILE_NAME          "SAVE.BIN"
#define SAVE_UTILITY_KEY                "PSPALATRO_KEY01"
#define SAVE_UTILITY_MAX_BUF_SIZE       (64u * 1024u)
#define SAVE_UTILITY_ERR_LOAD_NO_DATA   ((int)0x80110307)
#define SAVE_UTILITY_MAX_IDLE_FRAMES    60
// Dialog result before the utility writes one: a loop that idles out or never finishes is a failure.
#define SAVE_UTILITY_ERR_NOT_RUN        ((int)0x80110001)
// Exists while the legacy files hold a newer snapshot than the native copy (failed native write).
#define SAVE_UTILITY_STALE_FILE         "native.stale"

// Embedded ICON0 and PIC1 built by Makefile (`psp-ld -r -b binary`).
extern unsigned char _binary_media_pspalatro_icon_png_start[];
extern unsigned char _binary_media_pspalatro_icon_png_end[];
extern unsigned char _binary_media_pspalatro_pic_png_start[];
extern unsigned char _binary_media_pspalatro_pic_png_end[];

// Graphics state from graphics.c kept in sync after interactive dialogs.
extern void *g_last_frame_buffer;
extern int g_current_set_texture;
extern int g_current_filter;

// Weak no-op default so the build links cleanly while src/audio.c is owned separately;
// src/audio.c can define a strong audio_set_save_dialog_active(bool) to mute/pause BGM.
__attribute__((weak)) void audio_set_save_dialog_active(bool active)
{
    (void)active;
}

static SceUtilitySavedataParam __attribute__((aligned(64))) g_dialog;
static unsigned int __attribute__((aligned(16))) g_save_draw_list[2048];
static PspUtilitySavedataListSaveNewData g_new_data;
static char g_new_save_title[] = "New Save";

static char g_slot_list[][20] = {
    "0000",
    "0001",
    "0002",
    "0003",
    "0004",
    ""
};

// Runtime state and in-memory cache so menu returns avoid redundant savedata probes.
static bool g_initialized = false;
static bool g_native_active = true;
static bool g_migrated_from_legacy = false;
static bool g_stale = false;    // legacy files are the current copy; native is behind until a write succeeds
static bool g_has_run_cache = false;
static uint8_t *g_cached_run = NULL;
static size_t g_cached_run_len = 0;
static struct Profile g_cached_profile;
static bool g_has_profile_cache = false;

// ---- embedded artwork helpers ----------------------------------------------

struct AlignedAsset
{
    void *buf;
    size_t size;
};

static bool alloc_embedded_asset(const unsigned char *start, size_t size, struct AlignedAsset *out)
{
    out->buf = NULL;
    out->size = 0;
    if (size == 0) return false;
    void *mem = memalign(64, save_pack_aligned_size(size));
    if (mem == NULL) return false;
    memcpy(mem, start, size);
    out->buf = mem;
    out->size = size;
    return true;
}

static void free_embedded_asset(struct AlignedAsset *asset)
{
    free(asset->buf);
    asset->buf = NULL;
    asset->size = 0;
}

// ---- GU state restoration after interactive PSP utility dialogs ------------

static void restore_gu_state(void)
{
    sceGuStart(GU_DIRECT, g_save_draw_list);
    sceGuOffset(2048 - (SCREEN_WIDTH / 2), 2048 - (SCREEN_HEIGHT / 2));
    sceGuViewport(2048, 2048, SCREEN_WIDTH, SCREEN_HEIGHT);
    sceGuScissor(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuFrontFace(GU_CW);
    sceGuShadeModel(GU_SMOOTH);
    sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);

    sceGumMatrixMode(GU_PROJECTION);
    sceGumLoadIdentity();
    sceGumOrtho(0, SCREEN_WIDTH, SCREEN_HEIGHT, 0, -1, 1);

    sceGumMatrixMode(GU_VIEW);
    sceGumLoadIdentity();

    sceGumMatrixMode(GU_MODEL);
    sceGumLoadIdentity();

    sceGuFinish();
    sceGuSync(0, 0);

    g_current_set_texture = -1;
    g_current_filter = -1;
}

// ---- SceUtilitySavedataParam configuration & execution ---------------------

static void copy_cstr(char *dst, size_t dst_size, const char *src)
{
    if (dst_size == 0) return;
    size_t len = strlen(src);
    if (len >= dst_size) len = dst_size - 1;
    memcpy(dst, src, len);
    dst[len] = '\0';
}

static void configure_dialog_common(int mode, void *data_buf, size_t data_buf_size, size_t data_size,
                                    const char *detail, const struct AlignedAsset *icon0,
                                    const struct AlignedAsset *pic1)
{
    int lang = PSP_SYSTEMPARAM_LANGUAGE_ENGLISH;
    int btn = PSP_UTILITY_ACCEPT_CROSS;
    sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_LANGUAGE, &lang);
    sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_UNKNOWN, &btn);

    memset(&g_dialog, 0, sizeof(g_dialog));
    g_dialog.base.result = SAVE_UTILITY_ERR_NOT_RUN;
    g_dialog.base.size = sizeof(SceUtilitySavedataParam);
    g_dialog.base.language = lang;
    g_dialog.base.buttonSwap = btn;
    g_dialog.base.graphicsThread = 0x11;
    g_dialog.base.accessThread = 0x13;
    g_dialog.base.fontThread = 0x12;
    g_dialog.base.soundThread = 0x10;

    g_dialog.mode = mode;
    g_dialog.overwrite = 1;
    g_dialog.focus = PSP_UTILITY_SAVEDATA_FOCUS_LATEST;

    copy_cstr(g_dialog.key, sizeof(g_dialog.key), SAVE_UTILITY_KEY);
    copy_cstr(g_dialog.gameName, sizeof(g_dialog.gameName), SAVE_UTILITY_GAME_NAME);
    copy_cstr(g_dialog.saveName, sizeof(g_dialog.saveName), SAVE_UTILITY_AUTOSAVE_SLOT);
    copy_cstr(g_dialog.fileName, sizeof(g_dialog.fileName), SAVE_UTILITY_FILE_NAME);

    g_dialog.dataBuf = data_buf;
    g_dialog.dataBufSize = data_buf_size;
    g_dialog.dataSize = data_size;

    copy_cstr(g_dialog.sfoParam.title, sizeof(g_dialog.sfoParam.title), "PSPalatro");
    copy_cstr(g_dialog.sfoParam.savedataTitle, sizeof(g_dialog.sfoParam.savedataTitle), "PSPalatro Save Data");
    copy_cstr(g_dialog.sfoParam.detail, sizeof(g_dialog.sfoParam.detail),
              detail != NULL ? detail : "Game Progress");
    g_dialog.sfoParam.parentalLevel = 1;

    if (icon0 != NULL && icon0->buf != NULL)
    {
        g_dialog.icon0FileData.buf = icon0->buf;
        g_dialog.icon0FileData.bufSize = icon0->size;
        g_dialog.icon0FileData.size = icon0->size;
    }
    if (pic1 != NULL && pic1->buf != NULL)
    {
        g_dialog.pic1FileData.buf = pic1->buf;
        g_dialog.pic1FileData.bufSize = pic1->size;
        g_dialog.pic1FileData.size = pic1->size;
    }

    if (mode == PSP_UTILITY_SAVEDATA_LISTSAVE || mode == PSP_UTILITY_SAVEDATA_LISTLOAD)
    {
        g_dialog.saveNameList = g_slot_list;
        if (mode == PSP_UTILITY_SAVEDATA_LISTSAVE)
        {
            g_dialog.focus = PSP_UTILITY_SAVEDATA_FOCUS_FIRSTEMPTY;
            memset(&g_new_data, 0, sizeof(g_new_data));
            g_new_data.title = g_new_save_title;
            if (icon0 != NULL && icon0->buf != NULL)
            {
                g_new_data.icon0.buf = icon0->buf;
                g_new_data.icon0.bufSize = icon0->size;
                g_new_data.icon0.size = icon0->size;
            }
            g_dialog.newData = &g_new_data;
        }
    }
}

static bool run_dialog_loop(bool interactive)
{
    sceGuSync(0, 0);
    audio_set_save_dialog_active(true);
    sceKernelDcacheWritebackAll();

    int init_res = sceUtilitySavedataInitStart(&g_dialog);
    if (init_res < 0)
    {
        DEBUG_PRINTF("save_utility: InitStart failed: 0x%08x\n", (unsigned)init_res);
        audio_set_save_dialog_active(false);
        return false;
    }

    bool active = true;
    bool saw_progress = false;
    int idle_frames = 0;

    while (active)
    {
        if (interactive)
        {
            sceGuStart(GU_DIRECT, g_save_draw_list);
            sceGuClearColor(0xFF000000);
            sceGuClear(GU_COLOR_BUFFER_BIT);
            sceGuFinish();
            sceGuSync(0, 0);
        }

        int status = sceUtilitySavedataGetStatus();
        switch (status)
        {
            case PSP_UTILITY_DIALOG_INIT:
                saw_progress = true;
                break;
            case PSP_UTILITY_DIALOG_VISIBLE:
                saw_progress = true;
                sceUtilitySavedataUpdate(1);
                break;
            case PSP_UTILITY_DIALOG_QUIT:
                saw_progress = true;
                sceUtilitySavedataShutdownStart();
                break;
            case PSP_UTILITY_DIALOG_FINISHED:
                active = false;
                break;
            case PSP_UTILITY_DIALOG_NONE:
                if (saw_progress || ++idle_frames >= SAVE_UTILITY_MAX_IDLE_FRAMES)
                {
                    active = false;
                }
                break;
            default:
                active = false;
                break;
        }

        sceDisplayWaitVblankStart();
        if (interactive)
        {
            g_last_frame_buffer = sceGuSwapBuffers();
        }
    }

    if (interactive)
    {
        restore_gu_state();
    }

    audio_set_save_dialog_active(false);
    return true;
}

// ---- native read / write wrappers ------------------------------------------

static enum SaveNativeStatus native_read_raw(int mode, uint8_t **out_buf, size_t *out_size)
{
    *out_buf = NULL;
    *out_size = 0;

    uint8_t *buf = (uint8_t *)memalign(64, SAVE_UTILITY_MAX_BUF_SIZE);
    if (buf == NULL) return SAVE_NATIVE_ERROR;
    memset(buf, 0, SAVE_UTILITY_MAX_BUF_SIZE);

    bool interactive = (mode == PSP_UTILITY_SAVEDATA_LISTLOAD);
    configure_dialog_common(mode, buf, SAVE_UTILITY_MAX_BUF_SIZE, SAVE_UTILITY_MAX_BUF_SIZE, NULL, NULL, NULL);

    if (!run_dialog_loop(interactive))
    {
        free(buf);
        return SAVE_NATIVE_ERROR;
    }

    if (g_dialog.base.result == 0)
    {
        size_t sz = (size_t)g_dialog.dataSize;
        if (sz == 0 || sz > SAVE_UTILITY_MAX_BUF_SIZE) sz = SAVE_UTILITY_MAX_BUF_SIZE;
        *out_buf = buf;
        *out_size = sz;
        return SAVE_NATIVE_OK;
    }

    free(buf);
    if (g_dialog.base.result == SAVE_UTILITY_ERR_LOAD_NO_DATA)
    {
        return SAVE_NATIVE_NO_DATA;
    }
    DEBUG_PRINTF("save_utility: load result 0x%08x\n", (unsigned)g_dialog.base.result);
    return SAVE_NATIVE_ERROR;
}

static bool native_write_packed(int mode, const struct Profile *profile,
                                bool has_run, const uint8_t *run_data, size_t run_len,
                                int ante, int round, int wealth)
{
    uint8_t prof_bytes[PROFILE_FILE_SIZE];
    bool has_profile = (profile != NULL) && profile_serialize(profile, prof_bytes, sizeof(prof_bytes));
    if (profile != NULL && !has_profile) return false; /* never drop an existing profile from the pack */

    size_t packed_size = save_pack_size(has_profile ? PROFILE_FILE_SIZE : 0, has_run ? run_len : 0);
    size_t aligned_size = save_pack_aligned_size(packed_size);
    if (aligned_size > SAVE_UTILITY_MAX_BUF_SIZE) return false;

    uint8_t *buf = (uint8_t *)memalign(64, aligned_size);
    if (buf == NULL) return false;
    memset(buf, 0, aligned_size);

    size_t written = 0;
    if (!save_pack_encode(has_profile, has_profile ? prof_bytes : NULL, has_profile ? PROFILE_FILE_SIZE : 0,
                          has_run, has_run ? run_data : NULL, has_run ? run_len : 0,
                          buf, aligned_size, &written))
    {
        free(buf);
        return false;
    }

    char detail[128];
    save_pack_format_detail(has_run, ante, round, wealth,
                            profile != NULL ? profile->runs : 0u,
                            profile != NULL ? profile->wins : 0u,
                            detail, sizeof(detail));

    struct AlignedAsset icon0, pic1;
    alloc_embedded_asset(_binary_media_pspalatro_icon_png_start,
                         (size_t)(_binary_media_pspalatro_icon_png_end - _binary_media_pspalatro_icon_png_start), &icon0);
    alloc_embedded_asset(_binary_media_pspalatro_pic_png_start,
                         (size_t)(_binary_media_pspalatro_pic_png_end - _binary_media_pspalatro_pic_png_start), &pic1);

    bool interactive = (mode == PSP_UTILITY_SAVEDATA_LISTSAVE);
    configure_dialog_common(mode, buf, aligned_size, written, detail, &icon0, &pic1);

    bool ran = run_dialog_loop(interactive);
    bool ok = ran && (g_dialog.base.result == 0);

    free_embedded_asset(&pic1);
    free_embedded_asset(&icon0);
    free(buf);

    if (!ok)
    {
        DEBUG_PRINTF("save_utility: save failed (ran=%d result=0x%08x)\n", ran ? 1 : 0, (unsigned)g_dialog.base.result);
    }
    return ok;
}

// ---- legacy file helpers ---------------------------------------------------

static bool read_legacy_run_bytes(uint8_t **out_buf, size_t *out_len)
{
    *out_buf = NULL;
    *out_len = 0;

    FILE *f = fopen(SAVE_FILE_NAME, "rb");
    if (f == NULL) return false;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return false; }
    long sz = ftell(f);
    if (sz <= 16 || (size_t)sz > SAVEPACK_MAX_RUN_SIZE) { fclose(f); return false; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return false; }

    uint8_t *buf = (uint8_t *)malloc((size_t)sz);
    if (buf == NULL) { fclose(f); return false; }
    bool ok = fread(buf, 1, (size_t)sz, f) == (size_t)sz;
    fclose(f);

    if (ok && save_pack_has_valid_run_header(buf, (size_t)sz))
    {
        // Verify tail FNV-1a checksum before accepting for migration
        size_t payload_len = (size_t)sz - 16;
        uint32_t stored = (uint32_t)buf[sz - 4] |
                          ((uint32_t)buf[sz - 3] << 8) |
                          ((uint32_t)buf[sz - 2] << 16) |
                          ((uint32_t)buf[sz - 1] << 24);
        if (save_checksum(buf + 12, payload_len) == stored)
        {
            *out_buf = buf;
            *out_len = (size_t)sz;
            return true;
        }
    }

    free(buf);
    return false;
}

static bool legacy_has_run_header(void)
{
    FILE *f = fopen(SAVE_FILE_NAME, "rb");
    if (f == NULL) return false;
    uint8_t head[12];
    bool ok = fread(head, 1, sizeof(head), f) == sizeof(head) &&
              save_pack_has_valid_run_header(head, sizeof(head));
    fclose(f);
    return ok;
}

static bool file_exists(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return false;
    fclose(f);
    return true;
}

static bool stale_marker_exists(void)
{
    return file_exists(SAVE_UTILITY_STALE_FILE);
}

// Native write failed (or native is off): make the legacy files a full current snapshot of the
// caches (profile, run or no run) and mark native stale so the next boot prefers them.
static bool legacy_snapshot(void)
{
    bool ok = true;
    // Always write the profile (commit_native does too): the marker is only honoured next to a profile.dat.
    ok = profile_save(&g_cached_profile, PROFILE_FILE_NAME);
    if (g_has_run_cache && g_cached_run != NULL)
    {
        FILE *f = fopen(SAVE_FILE_NAME, "wb");
        if (f == NULL) ok = false;
        else
        {
            if (fwrite(g_cached_run, 1, g_cached_run_len, f) != g_cached_run_len) ok = false;
            if (fclose(f) != 0) ok = false;
        }
    }
    else
    {
        if (remove(SAVE_FILE_NAME) != 0 && file_exists(SAVE_FILE_NAME)) ok = false;
    }
    g_stale = true; // in-session the caches are the truth even if the snapshot failed
    if (!ok) return false; // a partial snapshot must not get a marker that lets it beat native next boot
    FILE *m = fopen(SAVE_UTILITY_STALE_FILE, "wb");
    if (m == NULL) return false;
    bool wrote = fputc('1', m) != EOF;
    return fclose(m) == 0 && wrote;
}

// Native write that retries every call (never latches off) and clears the stale marker on success.
static bool commit_native(const struct Profile *profile, bool has_run, const uint8_t *run, size_t run_len,
                          int ante, int round, int wealth)
{
    if (!g_native_active) return false;
    if (!native_write_packed(PSP_UTILITY_SAVEDATA_AUTOSAVE, profile, has_run, run, run_len, ante, round, wealth))
    {
        return false;
    }
    if (g_stale)
    {
        if (remove(SAVE_UTILITY_STALE_FILE) == 0 || !stale_marker_exists()) g_stale = false;
    }
    return true;
}

// Takes ownership of buf (malloc'd).
static void cache_take_run(uint8_t *buf, size_t len)
{
    free(g_cached_run);
    g_cached_run = buf;
    g_cached_run_len = len;
    g_has_run_cache = true;
}

static void cache_set_run(const uint8_t *data, size_t len)
{
    free(g_cached_run);
    g_cached_run = NULL;
    g_cached_run_len = 0;
    g_has_run_cache = false;

    if (data == NULL || len == 0) return;
    g_cached_run = (uint8_t *)malloc(len);
    if (g_cached_run != NULL)
    {
        memcpy(g_cached_run, data, len);
        g_cached_run_len = len;
        g_has_run_cache = true;
    }
}

// ---- one-time init + migration ---------------------------------------------

static void save_utility_ensure_init(void)
{
    if (g_initialized) return;
    g_initialized = true;

    profile_init(&g_cached_profile);
    g_has_profile_cache = false;
    g_has_run_cache = false;

    uint8_t *native_buf = NULL;
    size_t native_size = 0;
    struct SavePackView view;
    memset(&view, 0, sizeof(view));

    bool stale = stale_marker_exists();
    enum SaveNativeStatus status = native_read_raw(PSP_UTILITY_SAVEDATA_AUTOLOAD, &native_buf, &native_size);
    if (status == SAVE_NATIVE_OK && !save_pack_decode(native_buf, native_size, &view))
    {
        status = SAVE_NATIVE_ERROR;
    }

    struct Profile legacy_prof;
    bool has_legacy_prof = false;
    uint8_t *legacy_run = NULL;
    size_t legacy_run_len = 0;
    bool has_legacy_run = false;

    if (status != SAVE_NATIVE_OK || stale)
    {
        has_legacy_prof = profile_load(&legacy_prof, PROFILE_FILE_NAME);
        has_legacy_run = read_legacy_run_bytes(&legacy_run, &legacy_run_len);
    }
    status = save_pack_apply_stale_marker(status, stale, has_legacy_prof);

    enum SaveMigrationAction action = save_pack_decide_migration(status, has_legacy_prof, has_legacy_run);

    switch (action)
    {
        case SAVE_MIGRATE_USE_NATIVE:
            g_native_active = true;
            if (stale) remove(SAVE_UTILITY_STALE_FILE); // no profile.dat to pair with: marker is useless
            if (view.has_profile && profile_deserialize(&g_cached_profile, view.profile_data, view.profile_len))
            {
                g_has_profile_cache = true;
            }
            if (view.has_run && save_pack_has_valid_run_header(view.run_data, view.run_len))
            {
                cache_set_run(view.run_data, view.run_len);
            }
            break;

        case SAVE_MIGRATE_FROM_LEGACY:
            if (has_legacy_prof)
            {
                g_cached_profile = legacy_prof;
                g_has_profile_cache = true;
            }
            if (has_legacy_run)
            {
                cache_set_run(legacy_run, legacy_run_len);
            }
            // Migrate without touching legacy save.dat / profile.dat. A failed write stays retryable;
            // until one succeeds the legacy files are the current copy (g_stale).
            g_native_active = true;
            g_migrated_from_legacy = true;
            g_stale = true;
            commit_native(&g_cached_profile, g_has_run_cache, g_cached_run, g_cached_run_len, 1, 0, 0);
            break;

        case SAVE_MIGRATE_FRESH_NATIVE:
            g_native_active = true;
            break;

        case SAVE_MIGRATE_FALLBACK_LEGACY:
        default:
            g_native_active = false;
            if (has_legacy_prof)
            {
                g_cached_profile = legacy_prof;
                g_has_profile_cache = true;
            }
            if (has_legacy_run) cache_set_run(legacy_run, legacy_run_len);
            break;
    }

    free(native_buf);
    free(legacy_run);
}

// ---- public API ------------------------------------------------------------

bool save_utility_load_profile(struct Profile *profile)
{
    save_utility_ensure_init();
    if (profile != NULL) *profile = g_cached_profile;
    return g_has_profile_cache;
}

bool save_utility_save_profile(const struct Profile *profile)
{
    if (profile == NULL) return false;
    save_utility_ensure_init();

    g_cached_profile = *profile;
    g_has_profile_cache = true;

    if (commit_native(&g_cached_profile, g_has_run_cache, g_cached_run, g_cached_run_len,
                      g_game_state.ante, g_game_state.round, g_game_state.wealth))
    {
        return true;
    }
    return legacy_snapshot();
}

bool save_utility_save_run(const struct GameState *state, const struct Profile *profile)
{
    if (state == NULL) return false;
    save_utility_ensure_init();

    if (profile != NULL)
    {
        g_cached_profile = *profile;
        g_has_profile_cache = true;
    }

    size_t run_len = save_serialized_size(state);
    uint8_t *run_buf = (uint8_t *)malloc(run_len);
    if (run_buf == NULL) return false;

    if (!save_serialize(state, run_buf, run_len))
    {
        free(run_buf);
        return false;
    }

    bool ok = commit_native(&g_cached_profile, true, run_buf, run_len,
                            state->ante, state->round, state->wealth);
    cache_take_run(run_buf, run_len);
    return ok || legacy_snapshot();
}

bool save_utility_load_run(struct GameState *state)
{
    if (state == NULL) return false;
    save_utility_ensure_init();

    if (g_native_active && !g_stale) // stale: the legacy files are newer than the native copy
    {
        uint8_t *native_buf = NULL;
        size_t native_size = 0;
        enum SaveNativeStatus status = native_read_raw(PSP_UTILITY_SAVEDATA_AUTOLOAD, &native_buf, &native_size);
        if (status == SAVE_NATIVE_OK)
        {
            struct SavePackView view;
            bool ok = save_pack_decode(native_buf, native_size, &view) &&
                      view.has_run &&
                      save_deserialize(state, view.run_data, view.run_len);
            if (ok)
            {
                cache_set_run(view.run_data, view.run_len);
            }
            free(native_buf);
            return ok;
        }
        free(native_buf);
        if (status == SAVE_NATIVE_NO_DATA)
        {
            cache_set_run(NULL, 0);
            return false;
        }
        // Transient error: stay native; serve the boot/last-saved copy, never an older legacy file.
        if (g_has_run_cache && g_cached_run != NULL) return save_deserialize(state, g_cached_run, g_cached_run_len);
        return false;
    }

    return save_load_game_state_from_file(state, SAVE_FILE_NAME);
}

bool save_utility_has_run(void)
{
    save_utility_ensure_init();
    if (g_native_active || g_stale)
    {
        return g_has_run_cache;
    }
    return legacy_has_run_header();
}

void save_utility_delete_run(const struct Profile *profile)
{
    save_utility_ensure_init();

    if (profile != NULL)
    {
        g_cached_profile = *profile;
        g_has_profile_cache = true;
    }

    bool had_run = g_has_run_cache;
    cache_set_run(NULL, 0);

    // A failed native delete leaves a tombstone: legacy snapshot without a run + stale marker, so the
    // next boot (or the next successful write) replaces the native run. Retried on every later save.
    bool need_native = !g_native_active || had_run || g_stale;
    if (need_native && !commit_native(&g_cached_profile, false, NULL, 0, 0, 0, 0))
    {
        legacy_snapshot();
    }

    if (save_pack_should_delete_legacy_file(g_native_active, g_migrated_from_legacy))
    {
        remove(SAVE_FILE_NAME);
    }
}

bool save_utility_run_save_dialog(const struct GameState *state, const struct Profile *profile)
{
    if (state == NULL) return false;
    save_utility_ensure_init();

    const struct Profile *p = profile != NULL ? profile : &g_cached_profile;
    size_t run_len = save_serialized_size(state);
    uint8_t *run_buf = (uint8_t *)malloc(run_len);
    if (run_buf == NULL) return false;

    bool ok = save_serialize(state, run_buf, run_len) &&
              native_write_packed(PSP_UTILITY_SAVEDATA_LISTSAVE, p,
                                  true, run_buf, run_len,
                                  state->ante, state->round, state->wealth);
    free(run_buf);
    return ok;
}

bool save_utility_run_load_dialog(struct GameState *state, struct Profile *profile)
{
    if (state == NULL) return false;
    save_utility_ensure_init();

    uint8_t *native_buf = NULL;
    size_t native_size = 0;
    enum SaveNativeStatus status = native_read_raw(PSP_UTILITY_SAVEDATA_LISTLOAD, &native_buf, &native_size);
    if (status != SAVE_NATIVE_OK)
    {
        free(native_buf);
        return false;
    }

    struct SavePackView view;
    bool ok = save_pack_decode(native_buf, native_size, &view) &&
              view.has_run &&
              save_deserialize(state, view.run_data, view.run_len);
    if (ok && profile != NULL && view.has_profile)
    {
        struct Profile loaded_prof;
        if (profile_deserialize(&loaded_prof, view.profile_data, view.profile_len))
        {
            *profile = loaded_prof;
            g_cached_profile = loaded_prof;
            g_has_profile_cache = true;
        }
    }
    free(native_buf);
    return ok;
}
