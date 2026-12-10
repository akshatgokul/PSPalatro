#include "global.h"

SceCtrlData g_pad, g_last_pad;

#ifdef AUTOPLAY
// Test builds only (make AUTOPLAY=1): replays button presses from "autoplay.txt" in the
// game folder so several emulator instances can be driven without window focus.
// One entry per line: <start_frame> <hold_frames> <button>[+<button>...]; '#' starts a comment.
// Frame 0 is the first main-loop frame. Real pad input is still ORed in.
#define AUTOPLAY_MAX 1024

struct AutoplayEntry { unsigned start, hold, buttons; };

static struct AutoplayEntry g_autoplay[AUTOPLAY_MAX];
static int g_autoplay_count = 0;
static unsigned g_autoplay_frame = 0;
static bool g_autoplay_loaded = false;

static unsigned autoplay_button(const char *name, size_t len)
{
    static const struct { const char *name; unsigned bit; } map[] = {
        { "cross", PSP_CTRL_CROSS }, { "circle", PSP_CTRL_CIRCLE }, { "square", PSP_CTRL_SQUARE },
        { "triangle", PSP_CTRL_TRIANGLE }, { "l", PSP_CTRL_LTRIGGER }, { "r", PSP_CTRL_RTRIGGER },
        { "up", PSP_CTRL_UP }, { "down", PSP_CTRL_DOWN }, { "left", PSP_CTRL_LEFT },
        { "right", PSP_CTRL_RIGHT }, { "start", PSP_CTRL_START }, { "select", PSP_CTRL_SELECT }
    };
    for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++)
    {
        if (strlen(map[i].name) == len && strncmp(map[i].name, name, len) == 0) return map[i].bit;
    }
    return 0;
}

static void autoplay_load()
{
    g_autoplay_loaded = true;
    FILE *f = fopen("autoplay.txt", "r");
    if (!f) return;

    char line[128];
    while (g_autoplay_count < AUTOPLAY_MAX && fgets(line, sizeof(line), f))
    {
        unsigned start, hold;
        char buttons[96];
        if (line[0] == '#' || sscanf(line, "%u %u %95s", &start, &hold, buttons) != 3) continue;

        unsigned mask = 0;
        const char *p = buttons;
        while (*p)
        {
            const char *end = strchr(p, '+');
            size_t len = end ? (size_t)(end - p) : strlen(p);
            mask |= autoplay_button(p, len);
            p += len + (end ? 1 : 0);
        }
        g_autoplay[g_autoplay_count++] = (struct AutoplayEntry){ start, hold, mask };
    }
    fclose(f);
}
#endif

#ifdef AUTOTEST
// Self-test builds only: buttons the self-test holds this frame, ORed into the pad like AUTOPLAY.
static unsigned g_input_inject = 0;

void input_inject(unsigned buttons)
{
    g_input_inject = buttons;
}
#endif

void input_init()
{
    sceCtrlSetSamplingCycle(0);
	sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
}

void input_update()
{
    memcpy(&g_last_pad, &g_pad, sizeof(SceCtrlData));
#ifdef AUTOTEST
    sceCtrlPeekBufferPositive(&g_pad, 1);      // Read blocks until the next vblank; the self-test runs unthrottled
#else
    sceCtrlReadBufferPositive(&g_pad, 1);
#endif

#ifdef AUTOPLAY
    if (!g_autoplay_loaded) autoplay_load();
    for (int i = 0; i < g_autoplay_count; i++)
    {
        const struct AutoplayEntry *e = &g_autoplay[i];
        if (g_autoplay_frame >= e->start && g_autoplay_frame < e->start + e->hold) g_pad.Buttons |= e->buttons;
    }
    g_autoplay_frame++;
#endif
#ifdef AUTOTEST
    g_pad.Buttons |= g_input_inject;
#endif
}

bool input_is_button_down(unsigned int button)
{
    return g_pad.Buttons & button;
}

bool input_was_button_pressed(unsigned int button)
{
    return !(g_last_pad.Buttons & button) && (g_pad.Buttons & button);
}

bool input_was_button_released(unsigned int button)
{
    return (g_last_pad.Buttons & button) && !(g_pad.Buttons & button);
}
