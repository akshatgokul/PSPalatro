#include "global.h"
#include "audio.h"
#include "platform.h"
#ifdef AUTOTEST
#include "selftest.h"
#endif

PSP_MODULE_INFO("PSPalatro", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

/* Modular build: each src file is compiled separately and linked
 * (see Makefile OBJS). global.h declares the shared types/prototypes. */

struct DebugInfo g_debug_info;


#if defined(DEBUG) || defined(AUTOTEST)
// Largest single malloc that still succeeds (64 KB steps): the real headroom, whatever the heap setup.
static int main_probe_heap_kb()
{
    int lo = 0, hi = 32 * 1024;
    while (hi - lo > 64)
    {
        int mid = (lo + hi) / 2;
        void *p = malloc((size_t)mid * 1024);
        if (p) { free(p); lo = mid; } else hi = mid;
    }
    return lo;
}

// Logged at boot so a PPSSPP / real PSP run measures the budget (4 MB headroom on the 32 MB model).
static void main_log_memory(const char *where)
{
    struct mallinfo mi = mallinfo();
    char str[112];
    snprintf(str, sizeof(str), "mem %s: heap used %d KB, largest free block %d KB, kernel max free %d KB", where,
             mi.uordblks / 1024, main_probe_heap_kb(), (int)(sceKernelMaxFreeMemSize() / 1024));
    DEBUG_PRINTF("%s\n", str);
#ifdef AUTOTEST
    FILE *f = fopen("memory.txt", "a");
    if (f) { fprintf(f, "%s\n", str); fclose(f); }
#endif
}
#endif

// MSCM devctl 0x02025806 reports 1 while a Memory Stick is inserted. Unknown answers count as present.
static bool main_memstick_present()
{
    int state = 1;
    if (sceIoDevctl("mscmhc0:", 0x02025806, NULL, 0, &state, sizeof(state)) < 0) return true;
    return state == 1;
}

// Polled twice a second. The run lives in RAM and save_utility retries every save, so a pulled
// stick only costs saves until it is back; the banner says so instead of failing silently.
static void main_check_memstick()
{
    static unsigned frame = 0;
    if (frame++ % 30 != 0 || main_memstick_present()) return;
    graphics_set_status_banner("Memory Stick removed: run kept in memory, reinsert to save", 45);
}

bool init_more_stuff()
{
    game_draw_loading_text("PSPalatro " PSPALATRO_VERSION, COLOR_WHITE, COLOR_BLACK);
    if (!game_init_load_file_values()) return false;

    if (g_settings.overclock)
    {
        game_draw_loading_text("Setting CPU clock to 333Mhz", COLOR_WHITE, COLOR_BLACK);
        scePowerSetClockFrequency(333, 333, 166);
    }

    if (!archive_open(g_settings.archive_file_name)) return false;

    game_draw_loading_text("Initializing game logic", COLOR_WHITE, COLOR_BLACK);
    game_init_logic();

    if (!game_init_draw()) return false;

    game_draw_loading_text("Draw initialized", COLOR_WHITE, COLOR_BLACK);

    if (g_settings.audio)
    {
        game_draw_loading_text("Loading audio file", COLOR_WHITE, COLOR_BLACK);
        audio_load_sfx();
    }

    // The archive is kept open for the whole run (per plan §5.1: spectral
    // packs and multi-track BGM re-read it later). It is never explicitly
    // closed: zip_close on a 55 MB file source stalls the emulated PSP.
    // The process teardown (sceKernelExitGame) reclaims everything anyway.
    game_draw_loading_text("Entering game loop", COLOR_WHITE, COLOR_BLACK);

    event_init();
    menu_init();
#if defined(DEBUG) || defined(AUTOTEST)
    main_log_memory("after boot");
#endif
    game_draw_loading_text("Starting", COLOR_WHITE, COLOR_BLACK);

    return true;
}

// Vanilla PITCH_MOD (modulate_sound): BGM at half speed while the Game Over panel is up.
// shortcut: local stand-in until core/flow.h grows flow_music_speed; switch to it then.
static float main_music_pitch_mod()
{
    bool game_over = !menu_is_active() && g_game_state.stage == GAME_STAGE_INGAME &&
                     g_game_state.sub_stage == GAME_SUBSTAGE_INGAME_LOST_END;
    return game_over ? 0.5f : 1.0f;
}

void main_frame(bool draw)
{
    if (g_settings.audio)
    {
        audio_set_music_pitch_mod(main_music_pitch_mod());
        audio_update();
    }
    input_update();
    main_check_memstick();
    if (menu_is_active())
    {
        menu_update();
        if (draw) menu_draw();
    }
    else
    {
        game_update();
        if (draw) game_draw();
    }
}

// Serve a save request from the exit / power callbacks. Returns once it is answered:
// written, not applicable at this stage, or (give_up) still busy.
static void main_service_save_request(bool give_up)
{
    if (!callbacks_save_requested()) return;
    int result = game_autosave_on_exit();
    if (result != FLOW_SNAP_WAIT || give_up) callbacks_save_finished();
}

int main(int argc, char **argv)
{
    DEBUG_PRINTF("PSPalatro");

    setup_callbacks();

    sceKernelDcacheWritebackAll();

    audio_init();

    graphics_init();

    input_init();

    game_init_draw_load_fonts();

    if (init_more_stuff())
    {
#ifdef AUTOTEST
        selftest_run();
#else
        while(running() && !menu_quit_requested())
        {
            main_frame(true);
            main_service_save_request(false);
        }
        // HOME quit: let a running score/animation event finish (logic only, no drawing), then one snapshot
        for (int i = 0; i < 300 && callbacks_save_requested(); i++)
        {
            main_service_save_request(false);
            if (!callbacks_save_requested()) break;
            automated_event_run();
            event_run();
        }
        main_service_save_request(true);
#endif
    }
    else
    {
        while(running())
        {
            graphics_begin_draw();
            graphics_end_draw();
        }
    }

    if (g_settings.audio)
    {
        audio_stop();
    }

    audio_end();

    sceGuTerm();
	sceKernelExitGame();

    return 0;
}
