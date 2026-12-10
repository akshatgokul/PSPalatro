#pragma once

#include <stdint.h>
#include <stdbool.h>

// Balatro palette (globals.lua G.C), packed as PSP ABGR.
#define UI_HEX(rgb) (0xFF000000u | (((rgb) & 0xFFu) << 16) | ((rgb) & 0xFF00u) | (((rgb) >> 16) & 0xFFu))

#define UI_RED          UI_HEX(0xFE5F55)
#define UI_BLUE         UI_HEX(0x009DFF)
#define UI_MONEY        UI_HEX(0xF3B958)
#define UI_GOLD         UI_HEX(0xEAC058)
#define UI_ORANGE       UI_HEX(0xFDA200)
#define UI_FILTER       UI_HEX(0xFF9A00)
#define UI_GREEN        UI_HEX(0x4BC292)
#define UI_PURPLE       UI_HEX(0x8867A5)
#define UI_BLACK        UI_HEX(0x374244)
#define UI_L_BLACK      UI_HEX(0x4F6367)
#define UI_GREY         UI_HEX(0x5F7377)
#define UI_TEXT_DARK    UI_HEX(0x4F6367)
#define UI_BLIND_SMALL  UI_HEX(0x50846E)
#define UI_SPECTRAL     UI_HEX(0x4584FA)
#define UI_JOKER_GREY   UI_HEX(0xBFC7D5)
#define UI_WHITE        0xFFFFFFFFu
#define UI_SHADOW       0x50000000u

// Font ids (draw.c) for graphics_draw_text*: font_small and font_big are the same native 16 px
// m6x11plus atlas, font_huge its integer 2x (big numbers).
extern int font_small, font_big, font_huge;

uint32_t ui_mix(uint32_t a, uint32_t b, float t);
uint32_t ui_scale(uint32_t c, float f);
uint32_t ui_darken(uint32_t c, float t);
uint32_t ui_lighten(uint32_t c, float t);

bool draw_ui_init();
void draw_ui_rect(float x, float y, float w, float h, float r, uint32_t color);
void draw_ui_box(float x, float y, float w, float h, uint32_t color);
void draw_ui_button(float x, float y, float w, float h, uint32_t color, bool focused);
void draw_ui_debuff_overlay(float x, float y, float w, float h, float angle);
void draw_ui_background(uint32_t c1, uint32_t c2, uint32_t c3, float contrast, int time);

// Button glyphs from the game's gamepad_ui.png (PlayStation row; L/R use the plain-letter cells).
enum UiIcon
{
    UI_ICON_NONE,
    UI_ICON_CROSS, UI_ICON_CIRCLE, UI_ICON_SQUARE, UI_ICON_TRIANGLE, UI_ICON_L, UI_ICON_R,
    UI_ICON_START, UI_ICON_SELECT, UI_ICON_UP, UI_ICON_RIGHT, UI_ICON_DOWN, UI_ICON_LEFT,
    UI_ICON_COUNT
};

#define UI_PROMPT_ICONS 4

// One action of a prompt bar: up to 4 button glyphs (unused slots are UI_ICON_NONE), then the label.
struct UiPrompt
{
    int icons[UI_PROMPT_ICONS];
    const char *label;
};

#define UI_PROMPT_BAR_H 20.0f

void draw_ui_button_icon(int icon, float x, float y, float size);
// Full-width bar at the bottom of the screen; the prompts are measured and centred.
void draw_ui_prompt_bar(const struct UiPrompt *prompts, int count);

#ifdef DEBUG
// Per-frame renderer counters (graphics.c), shown by draw_ui_debug_overlay (SELECT toggles it).
struct GraphicsFrameStats
{
    int draw_calls, vertices, binds, glyphs, restarts;
    uint32_t update_us, draw_us, worst_us;  // worst_us: max update+draw over the last 120 frames
};
const struct GraphicsFrameStats *graphics_get_frame_stats();
void draw_ui_debug_overlay();
#endif
