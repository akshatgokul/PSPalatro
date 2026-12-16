// Title screen, New Run, seed entry, Options and the pause menu.
//
// While a menu is active main.c runs menu_update()/menu_draw() instead of
// game_update()/game_draw(), so the menus never touch the zone-based game input
// and draw everything themselves through the draw_ui.h / graphics.h API.

#include "global.h"
#include "draw_ui.h"

extern int tex_enhancers;   // draw.c: deck backs live in Enhancers.png

#define LOGO_PATH       "resources/textures/1x/balatro.png"
#define LOGO_WIDTH      333
#define LOGO_HEIGHT     216
#define SETTINGS_FILE   "settings.ini"
#define SETTINGS_BUFFER 4096

#define DECK_SHEET_CELL_W   71      // Enhancers.png cell pitch (deck u,v are cells)
#define DECK_SHEET_CELL_H   95
#define DECK_ART_W          69
#define DECK_ART_H          93

#define BUTTON_H            24.0f
#define LINE_H              13.0f

enum MenuScreen
{
    MENU_NONE,
    MENU_CLOSING,       // waits for the face buttons to be released so the game does not see the tail of a press
    MENU_TITLE,
    MENU_PLAY,
    MENU_NEW_RUN,
    MENU_CHALLENGES,
    MENU_SEED,
    MENU_OPTIONS,
    MENU_PAUSE
};

enum OptionRow
{
    OPTION_SPEED,
    OPTION_MUSIC,
    OPTION_SFX,
    OPTION_MOTION,
    OPTION_CONTRAST,
    OPTION_OVERCLOCK,
    OPTION_UNLOCK_ALL,
    OPTION_BACK,
    OPTION_COUNT
};

static const char *g_option_labels[OPTION_COUNT] = {
    "Game Speed", "Music Volume", "SFX Volume", "Card Motion", "High Contrast Cards", "Overclock", "Unlock All", "Back"
};

#define NOTICE_FRAMES   180

static struct
{
    enum MenuScreen screen;
    enum MenuScreen parent;         // where Options / New Run return to (title or pause)
    int cursor;
    int deck, stake;
    char seed[FLOW_SEED_MAX + 1];   // empty = Random
    int seed_cursor;
    bool has_save;
    bool quit;
    const char *notice;
    int notice_frames;
    int time;
    int logo_texture;
} g_menu;

static const char *const g_title_items[] = { "Play", "Options", "Quit" };
#define TITLE_ITEM_COUNT 3
static const char *const g_play_items[] = { "New Run", "Continue", "Challenges", "Back" };
static const char *const g_pause_items[] = { "Resume", "New Run", "Options", "Main Menu" };

// ---- helpers ----------------------------------------------------------------

static void menu_go(enum MenuScreen screen, int cursor)
{
    g_menu.screen = screen;
    g_menu.cursor = cursor;
}

static void menu_close()
{
    g_menu.screen = MENU_CLOSING;
}

static void menu_set_notice(const char *text)
{
    g_menu.notice = text;
    g_menu.notice_frames = NOTICE_FRAMES;
}

static int menu_stake_limit()
{
#ifdef AUTOPLAY
    return STAKE_COUNT - 1;
#else
    return flow_max_stake(g_settings.unlock_all, (int)game_get_profile()->stake_unlocked);
#endif
}

// Moves a vertical list cursor with the d-pad; returns true when CROSS confirms.
static bool menu_list_input(int count)
{
    int delta = input_was_button_pressed(INPUT_BUTTON_DOWN) - input_was_button_pressed(INPUT_BUTTON_UP);
    if (delta != 0)
    {
        g_menu.cursor = flow_wrap(g_menu.cursor, delta, count);
        audio_play_sfx(SFX_HIGHLIGHT1, 1.0f);
    }
    return input_was_button_pressed(INPUT_BUTTON_CROSS);
}

static void menu_open_title();

static void menu_back_to_parent()
{
    audio_play_sfx(SFX_CANCEL, 1.0f);
    if (g_menu.parent == MENU_TITLE) menu_open_title();
    else menu_go(g_menu.parent, 0);
}

static void menu_open_options(enum MenuScreen parent)
{
    g_menu.parent = parent;
    menu_go(MENU_OPTIONS, 0);
}

static void menu_open_new_run_screen(enum MenuScreen parent)
{
    g_menu.parent = parent;
    g_menu.deck = CLAMP(g_settings.deck, 0, DECK_TYPE_COUNT - 1);
    g_menu.stake = CLAMP(g_settings.stake, 0, menu_stake_limit());
    g_menu.seed[0] = '\0';
#ifdef AUTOPLAY
    if (g_settings.seed[0] != '\0' &&
        strcmp(g_settings.seed, "PSPALATRO") != 0 &&
        strcmp(g_settings.seed, "RANDOM") != 0)
    {
        for (const char *p = g_settings.seed; *p != '\0'; p++)
        {
            char ch = (*p >= 'a' && *p <= 'z') ? (char)(*p - 'a' + 'A') : *p;
            flow_seed_append(g_menu.seed, ch);
        }
    }
#endif
    menu_go(MENU_NEW_RUN, 0);
}

static void menu_open_title()
{
    g_menu.has_save = game_has_save();
    audio_set_music_stage(MUSIC_MENU);
    menu_go(MENU_TITLE, 0);
}

// ---- settings persistence ---------------------------------------------------

static char g_ini_a[SETTINGS_BUFFER];
static char g_ini_b[SETTINGS_BUFFER];

// Rewrites only the keys the Options screen owns; every other line of settings.ini is kept.
static bool menu_save_settings()
{
    size_t length = 0;
    FILE *f = fopen(SETTINGS_FILE, "rb");
    if (f != NULL)
    {
        length = fread(g_ini_a, 1, SETTINGS_BUFFER - 1, f);
        fclose(f);
    }

    char values[5][8];
    snprintf(values[0], sizeof(values[0]), "%d", g_settings.speed);
    snprintf(values[1], sizeof(values[1]), "%s", g_settings.move_cards ? "true" : "false");
    snprintf(values[2], sizeof(values[2]), "%s", g_settings.overclock ? "true" : "false");
    snprintf(values[3], sizeof(values[3]), "%s", g_settings.high_contrast ? "true" : "false");
    snprintf(values[4], sizeof(values[4]), "%s", g_settings.unlock_all ? "true" : "false");
    static const char *const keys[5] = { "speed", "move_cards", "overclock", "high_contrast", "unlock_all" };

    char *src = g_ini_a, *dst = g_ini_b;
    for (int i = 0; i < 5; i++)
    {
        length = flow_ini_set(src, length, keys[i], values[i], dst, SETTINGS_BUFFER);
        if (length == 0) return false;
        char *swap = src; src = dst; dst = swap;
    }

    f = fopen(SETTINGS_FILE, "wb");
    if (f == NULL) return false;
    bool ok = fwrite(src, 1, length, f) == length;
    if (fclose(f) != 0) ok = false;
    return ok && audio_save_volumes();
}

static void menu_apply_overclock()
{
    if (g_settings.overclock) scePowerSetClockFrequency(333, 333, 166);
    else scePowerSetClockFrequency(222, 222, 111);
}

// ---- input ------------------------------------------------------------------

// Profile box (bottom left): Triangle cycles P1 > P2 > P3 anywhere on the title screen; Left from the
// list focuses the box (cursor -1) and Cross cycles too. Right / Up / Down hands focus back to the list.
static void menu_cycle_profile()
{
    int next = (game_get_profile_slot() + 1) % SAVEPACK_SLOT_COUNT;
    if (!game_switch_profile(next)) return;
    audio_play_sfx(SFX_BUTTON, 1.0f);
    g_menu.has_save = game_has_save();
    static char notice[24];
    snprintf(notice, sizeof(notice), "Profile P%d", next + 1);
    menu_set_notice(notice);
}

static void menu_update_title()
{
    if (input_was_button_pressed(INPUT_BUTTON_TRIANGLE))
    {
        menu_cycle_profile();
        return;
    }
    if (g_menu.cursor < 0)
    {
        if (input_was_button_pressed(INPUT_BUTTON_CROSS)) menu_cycle_profile();
        if (input_was_button_pressed(INPUT_BUTTON_RIGHT) || input_was_button_pressed(INPUT_BUTTON_UP) ||
            input_was_button_pressed(INPUT_BUTTON_DOWN) || input_was_button_pressed(INPUT_BUTTON_CIRCLE))
        {
            audio_play_sfx(SFX_HIGHLIGHT1, 1.0f);
            g_menu.cursor = 0;
        }
        return;
    }
    if (input_was_button_pressed(INPUT_BUTTON_LEFT))
    {
        audio_play_sfx(SFX_HIGHLIGHT1, 1.0f);
        g_menu.cursor = -1;
        return;
    }
    if (!menu_list_input(TITLE_ITEM_COUNT)) return;
    audio_play_sfx(SFX_BUTTON, 1.0f);
    switch (g_menu.cursor)
    {
#ifdef AUTOPLAY
        // Always default to New Run in scripted autoplay so a prior shared SAVE.BIN
        // cannot hijack Title->Play->Cross into Continue and bypass MENU_NEW_RUN.
        case 0: menu_go(MENU_PLAY, 0); break;
#else
        case 0: menu_go(MENU_PLAY, g_menu.has_save ? 1 : 0); break;
#endif
        case 1: menu_open_options(MENU_TITLE); break;
        case 2: g_menu.quit = true; break;
    }
}

static void menu_update_play()
{
    if (input_was_button_pressed(INPUT_BUTTON_CIRCLE))
    {
        audio_play_sfx(SFX_CANCEL, 1.0f);
        menu_go(MENU_TITLE, 0);
        return;
    }
    if (!menu_list_input(4)) return;

    switch (g_menu.cursor)
    {
        case 0:
            audio_play_sfx(SFX_BUTTON, 1.0f);
            menu_open_new_run_screen(MENU_TITLE);
            break;
        case 1:
            if (!g_menu.has_save)
            {
                audio_play_sfx(SFX_CANCEL, 1.0f);
                break;
            }
            audio_play_sfx(SFX_BUTTON, 1.0f);
            if (game_continue_run())
            {
                menu_close();
            }
            else
            {
                g_menu.has_save = false;
                menu_set_notice("The saved run could not be loaded");
                g_menu.cursor = 0;
            }
            break;
        case 2:
            audio_play_sfx(SFX_BUTTON, 1.0f);
            menu_go(MENU_CHALLENGES, 0);
            break;
        case 3:
            audio_play_sfx(SFX_CANCEL, 1.0f);
            menu_go(MENU_TITLE, 0);
            break;
    }
}

// A starts the highlighted challenge (its own seed if it has one, else random), B goes back.
static void menu_update_challenges()
{
    if (input_was_button_pressed(INPUT_BUTTON_CIRCLE))
    {
        audio_play_sfx(SFX_CANCEL, 1.0f);
        menu_go(MENU_PLAY, 2);
        return;
    }
    if (!menu_list_input(CHALLENGE_COUNT)) return;

    audio_play_sfx(SFX_BUTTON, 1.0f);
    char seed[FLOW_SEED_MAX + 1];
    flow_seed_random(sceKernelGetSystemTimeLow() ^ ((uint32_t)g_menu.time * 2654435761u), seed);
    game_new_challenge_run(g_menu.cursor, seed);
    audio_set_music_stage(MUSIC_MENU);
    menu_close();
}

static void menu_update_new_run()
{
    int deck_delta = input_was_button_pressed(INPUT_BUTTON_RIGHT) - input_was_button_pressed(INPUT_BUTTON_LEFT);
    if (deck_delta != 0)
    {
        g_menu.deck = flow_wrap(g_menu.deck, deck_delta, DECK_TYPE_COUNT);
        audio_play_sfx(SFX_HIGHLIGHT1, 1.0f);
    }

    int stake_delta = input_was_button_pressed(INPUT_BUTTON_DOWN) - input_was_button_pressed(INPUT_BUTTON_UP);
    int stake = CLAMP(g_menu.stake + stake_delta, 0, menu_stake_limit());
    if (stake != g_menu.stake)
    {
        g_menu.stake = stake;
        audio_play_sfx(SFX_HIGHLIGHT2, 1.0f);
    }

    if (input_was_button_pressed(INPUT_BUTTON_SQUARE))
    {
        audio_play_sfx(SFX_BUTTON, 1.0f);
        g_menu.seed_cursor = 0;
        g_menu.screen = MENU_SEED;
    }
    else if (input_was_button_pressed(INPUT_BUTTON_TRIANGLE))
    {
        audio_play_sfx(SFX_BUTTON, 1.0f);
        g_menu.seed[0] = '\0';
    }
    else if (input_was_button_pressed(INPUT_BUTTON_CIRCLE))
    {
        menu_back_to_parent();
    }
    else if (input_was_button_pressed(INPUT_BUTTON_CROSS))
    {
        audio_play_sfx(SFX_BUTTON, 1.0f);
        char seed[FLOW_SEED_MAX + 1];
        if (g_menu.seed[0] != '\0')
        {
            strcpy(seed, g_menu.seed);
        }
        else
        {
            flow_seed_random(sceKernelGetSystemTimeLow() ^ ((uint32_t)g_menu.time * 2654435761u), seed);
        }
        game_new_run(g_menu.deck, g_menu.stake, seed);
        audio_set_music_stage(MUSIC_MENU);
        menu_close();
    }
}

#define SEED_COLUMNS    9
#define SEED_ROWS       (FLOW_SEED_CHAR_COUNT / SEED_COLUMNS)

static void menu_update_seed()
{
    int dx = input_was_button_pressed(INPUT_BUTTON_RIGHT) - input_was_button_pressed(INPUT_BUTTON_LEFT);
    int dy = input_was_button_pressed(INPUT_BUTTON_DOWN) - input_was_button_pressed(INPUT_BUTTON_UP);
    if (dx != 0 || dy != 0)
    {
        int col = flow_wrap(g_menu.seed_cursor % SEED_COLUMNS, dx, SEED_COLUMNS);
        int row = flow_wrap(g_menu.seed_cursor / SEED_COLUMNS, dy, SEED_ROWS);
        g_menu.seed_cursor = row * SEED_COLUMNS + col;
        audio_play_sfx(SFX_HIGHLIGHT1, 1.0f);
    }

    if (input_was_button_pressed(INPUT_BUTTON_CROSS))
    {
        audio_play_sfx(flow_seed_append(g_menu.seed, FLOW_SEED_CHARS[g_menu.seed_cursor]) ? SFX_BUTTON : SFX_CANCEL, 1.0f);
    }
    else if (input_was_button_pressed(INPUT_BUTTON_SQUARE))
    {
        flow_seed_backspace(g_menu.seed);
        audio_play_sfx(SFX_CARD_DESELECT, 1.0f);
    }
    else if (input_was_button_pressed(INPUT_BUTTON_TRIANGLE))
    {
        g_menu.seed[0] = '\0';
        audio_play_sfx(SFX_CARD_DESELECT, 1.0f);
    }
    else if (input_was_button_pressed(INPUT_BUTTON_CIRCLE) || input_was_button_pressed(INPUT_BUTTON_START))
    {
        audio_play_sfx(SFX_BUTTON, 1.0f);
        g_menu.screen = MENU_NEW_RUN;
    }
}

// Left/right on an option row; returns true when the value changed.
static bool menu_option_adjust(int row, int delta)
{
    switch (row)
    {
        case OPTION_SPEED:
        {
            int speed = CLAMP(g_settings.speed + delta, 1, 5);
            if (speed == g_settings.speed) return false;
            g_settings.speed = speed;
            return true;
        }
        case OPTION_MUSIC:
        {
            int volume = CLAMP(audio_get_music_volume() + delta, 0, 10);
            if (volume == audio_get_music_volume()) return false;
            audio_set_music_volume(volume);
            return true;
        }
        case OPTION_SFX:
        {
            int volume = CLAMP(audio_get_sfx_volume() + delta, 0, 10);
            if (volume == audio_get_sfx_volume()) return false;
            audio_set_sfx_volume(volume);
            return true;
        }
        case OPTION_MOTION:
            g_settings.move_cards = !g_settings.move_cards;
            return true;
        case OPTION_CONTRAST:
            g_settings.high_contrast = !g_settings.high_contrast;
            return true;
        case OPTION_OVERCLOCK:
            g_settings.overclock = !g_settings.overclock;
            menu_apply_overclock();
            return true;
        case OPTION_UNLOCK_ALL:
            g_settings.unlock_all = !g_settings.unlock_all;
            return true;
    }
    return false;
}

static void menu_leave_options()
{
    if (!menu_save_settings()) menu_set_notice("Could not write settings.ini");
    menu_back_to_parent();
}

static void menu_update_options()
{
    int delta = input_was_button_pressed(INPUT_BUTTON_RIGHT) - input_was_button_pressed(INPUT_BUTTON_LEFT);
    bool confirm = menu_list_input(OPTION_COUNT);

    if (g_menu.cursor == OPTION_BACK)
    {
        if (confirm) menu_leave_options();
    }
    else
    {
        bool toggle = g_menu.cursor >= OPTION_MOTION;   // on/off rows flip with any horizontal press or CROSS
        if (toggle && confirm) delta = 1;
        if (delta != 0 && menu_option_adjust(g_menu.cursor, delta)) audio_play_sfx(SFX_BUTTON, 1.0f);
    }

    if (input_was_button_pressed(INPUT_BUTTON_CIRCLE)) menu_leave_options();
}

static void menu_update_pause()
{
    if (input_was_button_pressed(INPUT_BUTTON_START))
    {
        audio_play_sfx(SFX_CANCEL, 1.0f);
        menu_close();
        return;
    }
    if (!menu_list_input(4)) return;

    audio_play_sfx(SFX_BUTTON, 1.0f);
    switch (g_menu.cursor)
    {
        case 0: menu_close(); break;
        case 1: menu_open_new_run_screen(MENU_PAUSE); break;
        case 2: menu_open_options(MENU_PAUSE); break;
        case 3:
            game_autosave_on_exit();
            menu_open_title();
            break;
    }
}

void menu_update()
{
    g_menu.time++;
    if (g_menu.notice_frames > 0) g_menu.notice_frames--;

    switch (g_menu.screen)
    {
        case MENU_CLOSING:
        {
            unsigned int held = INPUT_BUTTON_CROSS | INPUT_BUTTON_CIRCLE | INPUT_BUTTON_SQUARE | INPUT_BUTTON_TRIANGLE | INPUT_BUTTON_START;
            if (!input_is_button_down(held)) g_menu.screen = MENU_NONE;
            break;
        }
        case MENU_TITLE:    menu_update_title(); break;
        case MENU_PLAY:     menu_update_play(); break;
        case MENU_NEW_RUN:  menu_update_new_run(); break;
        case MENU_CHALLENGES: menu_update_challenges(); break;
        case MENU_SEED:     menu_update_seed(); break;
        case MENU_OPTIONS:  menu_update_options(); break;
        case MENU_PAUSE:    menu_update_pause(); break;
        default: break;
    }
}

// ---- drawing ----------------------------------------------------------------

static void menu_draw_button(float center_x, float y, float width, const char *label, uint32_t color, bool focused, bool enabled)
{
    draw_ui_button(center_x - width / 2.0f, y, width, BUTTON_H, enabled ? color : UI_GREY, focused);
    graphics_draw_text_center(font_small, label, center_x, y + BUTTON_H / 2.0f, 1.0f, enabled ? COLOR_WHITE : UI_JOKER_GREY);
}

// First item blue, last red (Quit / Back), the rest orange; Continue is greyed out without a save.
static void menu_draw_list(const char *const *items, int count, float top, float pitch, float width, bool play_menu)
{
    for (int i = 0; i < count; i++)
    {
        bool enabled = !(play_menu && i == 1 && !g_menu.has_save);
        uint32_t color = i == count - 1 ? UI_RED : i == 0 ? UI_BLUE : UI_ORANGE;
        menu_draw_button(SCREEN_WIDTH / 2.0f, top + i * pitch, width, items[i], color, g_menu.cursor == i, enabled);
    }
}

// Screen title: the 2x face of the UI font (integer scale only, see draw.c font notes).
static void menu_draw_title_text(const char *text)
{
    graphics_draw_text_center(font_huge, text, SCREEN_WIDTH / 2.0f, 13.0f, 1.0f, COLOR_WHITE);
}

#define CAPTION_Y   (SCREEN_HEIGHT - UI_PROMPT_BAR_H - 10.0f)

// One grey line of help just above the prompt bar.
static void menu_draw_caption(const char *text)
{
    graphics_draw_text_center(font_small, text, SCREEN_WIDTH / 2.0f, CAPTION_Y, 1.0f, UI_JOKER_GREY);
}

static void menu_draw_notice()
{
    if (g_menu.notice_frames <= 0 || g_menu.notice == NULL) return;
    float w = graphics_get_text_width(font_small, g_menu.notice) + 16.0f;
    draw_ui_box((SCREEN_WIDTH - w) / 2.0f, 8.0f, w, 20.0f, UI_RED);
    graphics_draw_text_center(font_small, g_menu.notice, SCREEN_WIDTH / 2.0f, 18.0f, 1.0f, COLOR_WHITE);
}

// Dark panel with a lighter rim, like the in-game modal panels.
static void menu_draw_panel(float x, float y, float w, float h)
{
    draw_ui_rect(x + 2.0f, y + 4.0f, w, h, 5.0f, UI_SHADOW);
    draw_ui_rect(x, y, w, h, 5.0f, UI_L_BLACK);
    draw_ui_rect(x + 2.0f, y + 2.0f, w - 4.0f, h - 4.0f, 4.0f, UI_BLACK);
}

// Word-wraps `text` into `lines` (at most `max_lines`), each no wider than `max_width`.
static int menu_wrap(const char *text, float max_width, char lines[][64], int max_lines)
{
    int count = 0;
    char line[64] = "";
    const char *p = text;
    while (*p != '\0' && count < max_lines)
    {
        char word[32];
        int n = 0;
        while (*p != '\0' && *p != ' ' && n < (int)sizeof(word) - 1) word[n++] = *p++;
        word[n] = '\0';
        while (*p == ' ') p++;

        char candidate[64];
        snprintf(candidate, sizeof(candidate), line[0] != '\0' ? "%s %s" : "%s%s", line, word);
        if (line[0] != '\0' && graphics_get_text_width(font_small, candidate) > max_width)
        {
            strcpy(lines[count++], line);
            snprintf(line, sizeof(line), "%s", word);
        }
        else
        {
            strcpy(line, candidate);
        }
    }
    if (line[0] != '\0' && count < max_lines) strcpy(lines[count++], line);
    return count;
}

// White rounded text box (hint style) with centred, colour-coded lines, sized to the widest line
// (at most `max_w`) and centred on `center_x`.
static void menu_draw_text_box(float center_x, float y, float max_w, const char *const *lines, int count)
{
    float w = 0.0f;
    for (int i = 0; i < count; i++) w = MAX(w, graphics_get_formatted_text_width(font_small, lines[i], NULL));
    w = MIN(w + 12.0f, max_w);
    float x = floorf(center_x - w / 2.0f);
    float h = LINE_H * count + 8.0f;
    draw_ui_rect(x + 1.0f, y + 3.0f, w, h, 4.0f, UI_SHADOW);
    draw_ui_rect(x, y, w, h, 4.0f, COLOR_WHITE);
    for (int i = 0; i < count; i++)
    {
        graphics_draw_text_formatted_center(font_small, lines[i], NULL, x + w / 2.0f, y + 4.0f + LINE_H / 2.0f + LINE_H * i, 1.0f, UI_TEXT_DARK);
    }
}

static void menu_draw_background()
{
    draw_ui_background(UI_RED, UI_BLUE, ui_darken(UI_BLACK, 0.4f), 3.0f, g_menu.time);
}

// The A of BALATRO is a real Ace of Spades card sitting in the logo's gap (game.lua main menu:
// a 1.2 * G.CARD_W card centred on the logo, whose sprite is 13 units wide).
static void menu_draw_logo_ace(float center_x, float center_y, float logo_w)
{
    const float card_w_to_logo_w = 1.2f * 2.4f * 35.0f / 41.0f / 13.0f;
    struct Card ace;
    memset(&ace, 0, sizeof(ace));
    ace.rank = CARD_RANK_ACE;
    ace.suit = CARD_SUIT_SPADES;
    ace.enhancement = CARD_ENHANCEMENT_NONE;
    ace.edition = CARD_EDITION_BASE;

    struct DrawObject draw;
    memset(&draw, 0, sizeof(draw));
    draw.x = center_x - CARD_WIDTH / 2.0f;
    draw.y = center_y - CARD_HEIGHT / 2.0f;
    draw.scale = logo_w * card_w_to_logo_w / CARD_WIDTH;
    draw.alpha = 1.0f;
    game_draw_card(&ace, &draw);
}

#define P1(a, label)        { { a }, label }
#define P2(a, b, label)     { { a, b }, label }

// Bottom-left profile box: label, a button with the active profile, and its stats. It lights up when focused.
static void menu_draw_profile_box()
{
    const float w = 78.0f, h = 66.0f, x = 8.0f, y = SCREEN_HEIGHT - UI_PROMPT_BAR_H - h - 8.0f;
    const bool focused = g_menu.cursor < 0;
    struct SaveSlotInfo info;
    save_utility_slot_info(game_get_profile_slot(), &info);

    menu_draw_panel(x, y, w, h);
    graphics_draw_text_center(font_small, "PROFILE", x + w / 2.0f, y + 12.0f, 1.0f, UI_JOKER_GREY);
    char label[16];
    snprintf(label, sizeof(label), "P%d", game_get_profile_slot() + 1);
    menu_draw_button(x + w / 2.0f, y + 21.0f, w - 14.0f, label, UI_ORANGE, focused, true);
    char stats[24];
    snprintf(stats, sizeof(stats), "%u wins", (unsigned)info.wins);
    graphics_draw_text_center(font_small, stats, x + w / 2.0f, y + h - 8.0f, 1.0f, info.has_run ? UI_MONEY : UI_JOKER_GREY);
}

static void menu_draw_title()
{
    float bob = sinf(g_menu.time * 0.04f) * 3.0f;
    float logo_w = LOGO_WIDTH * 0.58f, logo_h = LOGO_HEIGHT * 0.58f;
    if (g_menu.logo_texture >= 0)
    {
        graphics_set_texture(g_menu.logo_texture, GRAPHICS_TEXTURE_FILTER_LINEAR);
        graphics_draw_quad((SCREEN_WIDTH - logo_w) / 2.0f, 4.0f + bob, logo_w, logo_h, 0, 0, LOGO_WIDTH, LOGO_HEIGHT, COLOR_WHITE);
        menu_draw_logo_ace(SCREEN_WIDTH / 2.0f, 4.0f + bob + logo_h / 2.0f, logo_w);
    }
    else
    {
        graphics_draw_text_center(font_huge, "BALATRO", SCREEN_WIDTH / 2.0f, 66.0f + bob, 2.0f, COLOR_WHITE);
    }

    static const struct UiPrompt title_prompts[] = {
        P2(UI_ICON_UP, UI_ICON_DOWN, "Select"), P1(UI_ICON_CROSS, "Confirm"), P1(UI_ICON_TRIANGLE, "Profile")
    };
    static const struct UiPrompt play_prompts[] = {
        P2(UI_ICON_UP, UI_ICON_DOWN, "Select"), P1(UI_ICON_CROSS, "Confirm"), P1(UI_ICON_CIRCLE, "Back")
    };
    if (g_menu.screen == MENU_TITLE)
    {
        menu_draw_list(g_title_items, TITLE_ITEM_COUNT, 136.0f, 28.0f, 130.0f, false);
        menu_draw_profile_box();
        draw_ui_prompt_bar(title_prompts, 3);
        graphics_draw_text_center(font_small, "Fan project - not affiliated with", SCREEN_WIDTH / 2.0f, CAPTION_Y - 13.0f, 1.0f, UI_JOKER_GREY);
        graphics_draw_text_center(font_small, "Playstack or LocalThunk", SCREEN_WIDTH / 2.0f, CAPTION_Y, 1.0f, UI_JOKER_GREY);
    }
    else
    {
        menu_draw_list(g_play_items, 4, 124.0f, 28.0f, 130.0f, true);
        draw_ui_prompt_bar(play_prompts, 3);
    }
}

#define CH_ROWS     11
#define CH_ROW_H    15.0f
#define CH_LIST_W   250.0f

// Challenge list (scrolls) plus a details panel for the highlighted one. Text is wrapped, never scaled.
static void menu_draw_challenges()
{
    static const struct UiPrompt prompts[] = {
        P2(UI_ICON_UP, UI_ICON_DOWN, "Select"), P1(UI_ICON_CROSS, "Start"), P1(UI_ICON_CIRCLE, "Back")
    };
    menu_draw_background();
    menu_draw_title_text("Challenges");

    const float top = 38.0f, h = CH_ROWS * CH_ROW_H + 8.0f;
    menu_draw_panel(8.0f, top, CH_LIST_W, h);
    int first = CLAMP(g_menu.cursor - CH_ROWS / 2, 0, MAX(0, CHALLENGE_COUNT - CH_ROWS));
    for (int i = first; i < CHALLENGE_COUNT && i < first + CH_ROWS; i++)
    {
        float y = top + 4.0f + (i - first) * CH_ROW_H;
        bool sel = i == g_menu.cursor;
        if (sel) draw_ui_rect(12.0f, y, CH_LIST_W - 8.0f, CH_ROW_H - 1.0f, 3.0f, UI_ORANGE);
        graphics_draw_text(font_small, g_challenges[i].name, 18.0f, y + 1.0f, 1.0f, sel ? COLOR_WHITE : UI_JOKER_GREY);
    }

    const struct ChallengeDef *ch = &g_challenges[g_menu.cursor];
    float dx = 8.0f + CH_LIST_W + 6.0f, dw = SCREEN_WIDTH - 8.0f - dx;
    menu_draw_panel(dx, top, dw, h);
    char lines[8][64], buf[96];
    float y = top + 8.0f;
    int n = menu_wrap(ch->name, dw - 16.0f, lines, 3);
    for (int i = 0; i < n; i++, y += LINE_H) graphics_draw_text(font_small, lines[i], dx + 8.0f, y, 1.0f, COLOR_WHITE);
    y += 4.0f;
    snprintf(buf, sizeof(buf), "%d starting joker%s, %d ban%s", ch->joker_count, ch->joker_count == 1 ? "" : "s", ch->ban_count, ch->ban_count == 1 ? "" : "s");
    n = menu_wrap(buf, dw - 16.0f, lines, 3);
    for (int i = 0; i < n; i++, y += LINE_H) graphics_draw_text(font_small, lines[i], dx + 8.0f, y, 1.0f, UI_JOKER_GREY);
    {
        char rules[10][40];
        int rn = 0;
        if (ch->no_reward) snprintf(rules[rn++], 40, "No blind rewards");
        if (ch->no_extra_hand_money) snprintf(rules[rn++], 40, "No $ for spare hands");
        if (ch->no_interest) snprintf(rules[rn++], 40, "No interest");
        if (ch->no_shop_jokers) snprintf(rules[rn++], 40, "No Jokers in shop");
        if (ch->chips_dollar_cap) snprintf(rules[rn++], 40, "Chips capped by $");
        if (ch->all_eternal) snprintf(rules[rn++], 40, "Jokers are Eternal");
        if (ch->debuff_played_cards) snprintf(rules[rn++], 40, "Played cards debuffed");
        if (ch->inflation) snprintf(rules[rn++], 40, "Prices rise on buying");
        if (ch->flipped_cards) snprintf(rules[rn++], 40, "1 in %d cards face down", ch->flipped_cards);
        if (ch->discard_cost) snprintf(rules[rn++], 40, "Discard costs $%d", ch->discard_cost);
        for (int i = 0; i < rn && y + LINE_H <= top + h - 4.0f; i++, y += LINE_H)
            graphics_draw_text(font_small, rules[i], dx + 8.0f, y, 1.0f, COLOR_WHITE);
    }
    for (int i = 0; i < ch->joker_count && y + LINE_H <= top + h - 4.0f; i++, y += LINE_H)
        graphics_draw_text(font_small, g_joker_types[ch->jokers[i].type].name, dx + 8.0f, y, 1.0f, UI_MONEY);

    draw_ui_prompt_bar(prompts, 3);
}

#define PANEL_Y     31.0f
#define PANEL_H     180.0f
#define DECK_X      8.0f
#define DECK_W      262.0f
#define STAKE_X     (DECK_X + DECK_W + 6.0f)
#define STAKE_W     (SCREEN_WIDTH - 8.0f - STAKE_X)

static void menu_draw_deck_panel()
{
    const struct DeckDef *deck = &g_deck_defs[g_menu.deck];
    float x = DECK_X, y = PANEL_Y;
    float cx = x + DECK_W / 2.0f;

    menu_draw_panel(x, y, DECK_W, PANEL_H);
    static int cached_deck = -1;
    static float cached_name_w = 0.0f;
    if (cached_deck != g_menu.deck)
    {
        cached_name_w = graphics_get_text_width(font_small, deck->name);
        cached_deck = g_menu.deck;
    }
    graphics_draw_text_center(font_small, deck->name, cx, y + 13.0f, 1.0f, COLOR_WHITE);
    draw_ui_button_icon(UI_ICON_LEFT, cx - cached_name_w / 2.0f - 20.0f, y + 5.0f, 16.0f);
    draw_ui_button_icon(UI_ICON_RIGHT, cx + cached_name_w / 2.0f + 4.0f, y + 5.0f, 16.0f);

    // Deck back at its native 1x size: pixel-exact.
    float art_x = x + 10.0f, art_y = y + 28.0f;
    graphics_set_texture(tex_enhancers, GRAPHICS_TEXTURE_FILTER_NEAREST);
    graphics_draw_quad(art_x + 2.0f, art_y + 3.0f, DECK_ART_W, DECK_ART_H,
                       deck->u * DECK_SHEET_CELL_W + 1, deck->v * DECK_SHEET_CELL_H + 1, DECK_ART_W, DECK_ART_H, UI_SHADOW);
    graphics_draw_quad(art_x, art_y, DECK_ART_W, DECK_ART_H,
                       deck->u * DECK_SHEET_CELL_W + 1, deck->v * DECK_SHEET_CELL_H + 1, DECK_ART_W, DECK_ART_H, COLOR_WHITE);

    const char *lines[HINT_DECK_LENGTH];
    int count = 0;
    for (int i = 0; i < HINT_DECK_LENGTH; i++)
    {
        if (deck->hint_lines[i] != NULL) lines[count++] = deck->hint_lines[i];
    }
    float box_left = art_x + DECK_ART_W + 6.0f, box_right = x + DECK_W - 8.0f;
    float box_h = LINE_H * count + 8.0f;
    menu_draw_text_box((box_left + box_right) / 2.0f, art_y + (DECK_ART_H - box_h) / 2.0f, box_right - box_left, lines, count);

    char index[24];
    snprintf(index, sizeof(index), "Deck %d/%d", g_menu.deck + 1, DECK_TYPE_COUNT);
    graphics_draw_text_center(font_small, index, cx, y + PANEL_H - 14.0f, 1.0f, UI_JOKER_GREY);
}

static void menu_draw_stake_panel()
{
    float x = STAKE_X, y = PANEL_Y;
    int limit = menu_stake_limit();

    menu_draw_panel(x, y, STAKE_W, PANEL_H);
    for (int i = 0; i < STAKE_COUNT; i++)
    {
        float row_y = y + 6.0f + i * 14.0f;
        bool locked = i > limit;
        const struct StakeDef *stake = stake_get_def(i);
        if (i == g_menu.stake) draw_ui_rect(x + 6.0f, row_y, STAKE_W - 12.0f, 13.0f, 3.0f, UI_L_BLACK);
        draw_ui_rect(x + 10.0f, row_y + 2.0f, 9.0f, 9.0f, 4.5f, locked ? UI_GREY : stake->color);
        graphics_draw_text(font_small, locked ? "???" : stake->name, x + 25.0f, row_y + 1.0f, 1.0f, locked ? UI_GREY : COLOR_WHITE);
    }

    // The wrapped description only changes with the stake: wrap once, not every frame.
    static int wrapped_stake = -1;
    static char lines[4][64];
    static int count = 0;
    if (wrapped_stake != g_menu.stake)
    {
        const struct StakeDef *selected = stake_get_def(g_menu.stake);
        char text[96];
        snprintf(text, sizeof(text), "%s%s", selected->description, g_menu.stake > 0 ? ". Applies all previous Stakes" : "");
        count = menu_wrap(text, STAKE_W - 16.0f, lines, 4);
        wrapped_stake = g_menu.stake;
    }
    float text_top = y + 6.0f + STAKE_COUNT * 14.0f + 9.0f;
    for (int i = 0; i < count; i++)
    {
        graphics_draw_text_center(font_small, lines[i], x + STAKE_W / 2.0f, text_top + LINE_H * i, 1.0f, UI_JOKER_GREY);
    }
}

static void menu_draw_new_run()
{
    menu_draw_title_text("New Run");
    menu_draw_deck_panel();
    menu_draw_stake_panel();

    char seed[40];
    snprintf(seed, sizeof(seed), "Seed: %s", g_menu.seed[0] != '\0' ? g_menu.seed : "Random");
    float row_y = PANEL_Y + PANEL_H + 6.0f;
    menu_draw_button(DECK_X + DECK_W / 2.0f, row_y, 190.0f, seed, UI_BLUE, false, true);
    menu_draw_button(STAKE_X + STAKE_W / 2.0f, row_y, 150.0f, "Start Run", UI_GREEN, true, true);

    static const struct UiPrompt prompts[] = {
        P2(UI_ICON_LEFT, UI_ICON_RIGHT, "Deck"), P2(UI_ICON_UP, UI_ICON_DOWN, "Stake"), P1(UI_ICON_SQUARE, "Seed"),
        P1(UI_ICON_TRIANGLE, "Random"), P1(UI_ICON_CROSS, "Start"), P1(UI_ICON_CIRCLE, "Back")
    };
    draw_ui_prompt_bar(prompts, 6);
}

static void menu_draw_seed()
{
    menu_draw_title_text("Seed");

    char seed[FLOW_SEED_MAX + 1];
    memset(seed, '_', FLOW_SEED_MAX);
    seed[FLOW_SEED_MAX] = '\0';
    memcpy(seed, g_menu.seed, strlen(g_menu.seed));
    draw_ui_box(SCREEN_WIDTH / 2.0f - 84.0f, 32.0f, 168.0f, 32.0f, UI_BLACK);
    graphics_draw_text_center(font_huge, seed, SCREEN_WIDTH / 2.0f, 47.0f, 1.0f, COLOR_WHITE);

    const float cell = 40.0f;
    float left = (SCREEN_WIDTH - SEED_COLUMNS * cell) / 2.0f;
    for (int i = 0; i < FLOW_SEED_CHAR_COUNT; i++)
    {
        float x = left + (i % SEED_COLUMNS) * cell + 2.0f;
        float y = 74.0f + (i / SEED_COLUMNS) * 36.0f;
        char label[2] = { FLOW_SEED_CHARS[i], '\0' };
        draw_ui_button(x, y, cell - 4.0f, 28.0f, UI_ORANGE, g_menu.seed_cursor == i);
        graphics_draw_text_center(font_small, label, x + (cell - 4.0f) / 2.0f, y + 14.0f, 1.0f, COLOR_WHITE);
    }
    menu_draw_caption("Leave it empty for a random seed");

    static const struct UiPrompt prompts[] = {
        { { UI_ICON_UP, UI_ICON_DOWN, UI_ICON_LEFT, UI_ICON_RIGHT }, "Move" }, P1(UI_ICON_CROSS, "Add"),
        P1(UI_ICON_SQUARE, "Delete"), P1(UI_ICON_TRIANGLE, "Clear"), P1(UI_ICON_CIRCLE, "Done")
    };
    draw_ui_prompt_bar(prompts, 5);
}

static void menu_option_value(int row, char *out, size_t size)
{
    switch (row)
    {
        case OPTION_SPEED:      snprintf(out, size, "%d", g_settings.speed); break;
        case OPTION_MUSIC:      snprintf(out, size, "%d", audio_get_music_volume()); break;
        case OPTION_SFX:        snprintf(out, size, "%d", audio_get_sfx_volume()); break;
        case OPTION_MOTION:     snprintf(out, size, "%s", g_settings.move_cards ? "On" : "Off"); break;
        case OPTION_CONTRAST:   snprintf(out, size, "%s", g_settings.high_contrast ? "On" : "Off"); break;
        case OPTION_OVERCLOCK:  snprintf(out, size, "%s", g_settings.overclock ? "On" : "Off"); break;
        case OPTION_UNLOCK_ALL: snprintf(out, size, "%s", g_settings.unlock_all ? "On" : "Off"); break;
        default:                out[0] = '\0'; break;
    }
}

static void menu_draw_options()
{
    menu_draw_title_text("Options");
    menu_draw_panel(76.0f, 33.0f, 328.0f, 195.0f);

    for (int i = 0; i < OPTION_COUNT; i++)
    {
        float y = 39.0f + i * 22.0f;
        bool focused = g_menu.cursor == i;
        if (i == OPTION_BACK)
        {
            menu_draw_button(SCREEN_WIDTH / 2.0f, y + 2.0f, 120.0f, "Back", UI_RED, focused, true);
            continue;
        }
        if (focused) draw_ui_rect(84.0f, y, 312.0f, 19.0f, 3.0f, UI_L_BLACK);
        graphics_draw_text(font_small, g_option_labels[i], 94.0f, y + 4.0f, 1.0f, COLOR_WHITE);

        char value[16];
        menu_option_value(i, value, sizeof(value));
        uint32_t value_color = i < OPTION_MOTION ? UI_MONEY : !strcmp(value, "On") ? UI_GREEN : UI_RED;
        graphics_draw_text_center(font_small, value, 344.0f, y + 9.5f, 1.0f, value_color);
        if (focused && i < OPTION_MOTION)
        {
            float vw = graphics_get_text_width(font_small, value);
            draw_ui_button_icon(UI_ICON_LEFT, 344.0f - vw / 2.0f - 18.0f, y + 1.5f, 16.0f);
            draw_ui_button_icon(UI_ICON_RIGHT, 344.0f + vw / 2.0f + 2.0f, y + 1.5f, 16.0f);
        }
    }
    if (g_menu.cursor == OPTION_CONTRAST) menu_draw_caption("High Contrast Cards applies the next time the game starts");

    static const struct UiPrompt prompts[] = {
        P2(UI_ICON_UP, UI_ICON_DOWN, "Select"), P2(UI_ICON_LEFT, UI_ICON_RIGHT, "Change"), P1(UI_ICON_CROSS, "Toggle"), P1(UI_ICON_CIRCLE, "Back")
    };
    draw_ui_prompt_bar(prompts, 4);
}

static void menu_draw_pause()
{
    struct GameState *s = &g_game_state;
    menu_draw_panel(76.0f, 8.0f, 328.0f, 238.0f);
    menu_draw_title_text("Paused");

    char line[96];
    snprintf(line, sizeof(line), "%s  -  %s", g_deck_defs[s->selected_deck].name, stake_get_def(s->selected_stake)->name);
    graphics_draw_text_center(font_small, line, SCREEN_WIDTH / 2.0f, 38.0f, 1.0f, COLOR_WHITE);
    snprintf(line, sizeof(line), "Ante %d   Round %d   $%d   Seed %s", s->ante, s->round, s->wealth, rng_get_seed());
    graphics_draw_text_center(font_small, line, SCREEN_WIDTH / 2.0f, 52.0f, 1.0f, UI_JOKER_GREY);

    for (int i = 0; i < 4; i++)
    {
        menu_draw_button(SCREEN_WIDTH / 2.0f, 72.0f + i * 33.0f, 150.0f, g_pause_items[i], i == 0 ? UI_BLUE : i == 3 ? UI_RED : UI_ORANGE, g_menu.cursor == i, true);
    }
    menu_draw_caption("Main Menu saves your progress at the last checkpoint");

    static const struct UiPrompt prompts[] = {
        P2(UI_ICON_UP, UI_ICON_DOWN, "Select"), P1(UI_ICON_CROSS, "Confirm"), P1(UI_ICON_START, "Resume")
    };
    draw_ui_prompt_bar(prompts, 3);
}

void menu_draw()
{
    if (g_menu.screen == MENU_CLOSING)
    {
        game_draw();
        return;
    }

    graphics_begin_draw();
    if (g_menu.screen == MENU_PAUSE)
    {
        game_draw_board();
        draw_ui_rect(0.0f, 0.0f, SCREEN_WIDTH, SCREEN_HEIGHT, 0.0f, 0xB8000000);
    }
    else
    {
        menu_draw_background();
    }
    switch (g_menu.screen)
    {
        case MENU_TITLE:
        case MENU_PLAY:     menu_draw_title(); break;
        case MENU_NEW_RUN:  menu_draw_new_run(); break;
        case MENU_CHALLENGES: menu_draw_challenges(); break;
        case MENU_SEED:     menu_draw_seed(); break;
        case MENU_OPTIONS:  menu_draw_options(); break;
        case MENU_PAUSE:    menu_draw_pause(); break;
        default: break;
    }
    menu_draw_notice();
#ifdef DEBUG
    draw_ui_debug_overlay();
#endif
    graphics_end_draw();
}

// ---- entry points -----------------------------------------------------------

void menu_init()
{
    game_load_profile();
    g_menu.logo_texture = graphics_load_texture_from_archive_16bit(LOGO_PATH, 0, 0);
    g_menu.notice = NULL;
    menu_open_title();
}

bool menu_is_active()
{
    return g_menu.screen != MENU_NONE;
}

bool menu_quit_requested()
{
    return g_menu.quit;
}

// In-engine self-test (src/selftest.c): leave the title/pause menu without going through its buttons.
void menu_test_close()
{
    g_menu.screen = MENU_NONE;
}

void menu_open_pause()
{
    audio_play_sfx(SFX_BUTTON, 1.0f);
    g_menu.parent = MENU_PAUSE;
    menu_go(MENU_PAUSE, 0);
}

// Offered after a run ends: same screen as Play > New Run, Circle goes back to the title.
void menu_open_new_run()
{
    g_menu.has_save = game_has_save();
    menu_open_new_run_screen(MENU_TITLE);
    audio_set_music_stage(MUSIC_MENU);
}
