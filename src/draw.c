#include "global.h"
#include "draw_ui.h"
#include "core/jokers.h"

#define TEXTURE_CARD_WIDTH  69
#define TEXTURE_CARD_HEIGHT 93

#define BLIND_CHIP_WIDTH  32
#define BLIND_CHIP_HEIGHT 32

int tex_enhancers, tex_deck, tex_deck2, tex_gamepad_ui, tex_editions, tex_shop, tex_ui_assets;
int tex_jokers[2][4];
int tex_tarots[2][2];
int tex_boosters[2];
int tex_blind_chips[2][3];
static int tex_vouchers[2], tex_tags, tex_stickers, tex_stake_chips;

extern int g_run_info_tab;  // Run Info tab 0..2, defined and cycled by game.c / game_input.c

// m6x11plus is pixel-exact only on its native 16 px grid: font_big and font_small are that
// one atlas (one weight everywhere), font_huge its integer 2x for big numbers.
int font_big, font_small, font_huge;
static int font_loading;

#define GAMEPAD_UI_CROSS            0
#define GAMEPAD_UI_CIRCLE           1
#define GAMEPAD_UI_SQUARE           2
#define GAMEPAD_UI_TRIANGLE         3
#define GAMEPAD_UI_LEFT_TRIGGER     4
#define GAMEPAD_UI_RIGHT_TRIGGER    5

#define GAMEPAD_UI_COUNT            6

#define UI_ASSETS_CHIP              0
#define UI_ASSETS_ACE               1
#define UI_ASSETS_FACE              2
#define UI_ASSETS_NUMBER            3
#define UI_ASSETS_HEARTS            4
#define UI_ASSETS_DIAMONDS          5
#define UI_ASSETS_CLUBS             6
#define UI_ASSETS_SPADES            7

#define UI_ASSETS_COUNT             8

struct TexCoords
{
    int x, y;
}
g_enhancement_tex_coords[CARD_ENHANCEMENT_COUNT] = {
    { 71, 1 },  // CARD_ENHANCEMENT_NONE
    { 71, 95 },   // CARD_ENHANCEMENT_BONUS
    { 142, 95 },   // CARD_ENHANCEMENT_MULT
    { 213, 95 },   // CARD_ENHANCEMENT_WILD
    { 355, 95 },   // CARD_ENHANCEMENT_GLASS
    { 426, 95 },   // CARD_ENHANCEMENT_STEEL
    { 355, 1 },   // CARD_ENHANCEMENT_STONE
    { 426, 1 },   // CARD_ENHANCEMENT_GOLD
    { 284, 95 }    // CARD_ENHANCEMENT_LUCKY
},
g_gamepad_ui_text_coords[GAMEPAD_UI_COUNT] = {
    { 0, 32 }, // GAMEPAD_UI_CROSS
    { 32, 32 }, // GAMEPAD_UI_CIRCLE
    { 64, 32 }, // GAMEPAD_UI_SQUARE
    { 96, 32 }, // GAMEPAD_UI_TRIANGLE
    { 128, 64 }, // GAMEPAD_UI_LEFT_TRIGGER
    { 160, 64 }  // GAMEPAD_UI_RIGHT_TRIGGER
},
g_editions_tex_coords[CARD_EDITION_COUNT] = {
    { 1, 1 },   // CARD_EDITION_BASE
    { 143, 1 }, // CARD_EDITION_FOIL
    { 72, 1 }, // CARD_EDITION_HOLOGRAPHIC
    { 1, 1 }, // CARD_EDITION_POLYCHROME
    { 1, 1 },   // CARD_EDITION_NEGATIVE
},
g_ui_assets_tex_coords[UI_ASSETS_COUNT] = {
    { 0, 0 }, // UI_ASSETS_CHIP
    { 18, 0 }, // UI_ASSETS_ACE
    { 36, 0 }, // UI_ASSETS_FACE
    { 54, 0 }, // UI_ASSETS_NUMBER
    { 0, 18 }, // UI_ASSETS_HEARTS
    { 18, 18 }, // UI_ASSETS_DIAMONDS
    { 36, 18 }, // UI_ASSETS_CLUBS
    { 54, 18 }  // UI_ASSETS_SPADES
};

int32_t g_time = 0;

void game_init_draw_load_fonts()
{
    // font_big = graphics_load_font("font_big.png", 8, 8, 16, 16);
    // font_small = graphics_load_font("font_small.png", 6, 8, 16, 16);
    font_big = graphics_load_big_font();
    font_small = graphics_load_small_font();
    font_loading = font_small;
}

bool game_init_draw()
{
    char str[64];

    game_draw_loading_text("Loading Enhancers texture", COLOR_WHITE, COLOR_BLACK);
    if ((tex_enhancers = graphics_load_texture_from_archive_16bit("resources/textures/1x/Enhancers.png", 0, 0)) < 0) return false;

    game_draw_loading_text("Loading deck texture", COLOR_WHITE, COLOR_BLACK);
    struct Image deck_image = graphics_load_image_from_archive("resources/textures/1x/8BitDeck.png");
    if (deck_image.data == NULL) return false;
    game_draw_loading_text("Creating deck texture 0", COLOR_WHITE, COLOR_BLACK);
    tex_deck = graphics_load_texture_from_image_16bit(&deck_image, 0, 0);
    game_draw_loading_text("Creating deck texture 1", COLOR_WHITE, COLOR_BLACK);
    tex_deck2 = graphics_load_texture_from_image_16bit(&deck_image, (TEXTURE_CARD_WIDTH + 2) * 7, 0);
    graphics_destroy_image(&deck_image);

    struct Image joker_image = graphics_load_image_from_archive("resources/textures/1x/Jokers.png");
    if (joker_image.data == NULL) return false;
    for(int i = 0; i < 2; i++)
    {
        for(int j = 0; j < 4; j++)
        {
            DEBUG_PRINTF("Loading Jokers (%d; %d)\n", i, j);
            sprintf(str, "Creating joker texture %d", i*4+j);
            game_draw_loading_text(str, COLOR_WHITE, COLOR_BLACK);
            tex_jokers[i][j] = graphics_load_texture_from_image_16bit(&joker_image, i * (TEXTURE_CARD_WIDTH + 2) * 7, j * (TEXTURE_CARD_HEIGHT + 2) * 5);
        }
    }
    graphics_destroy_image(&joker_image);

    tex_gamepad_ui = graphics_load_texture_from_archive_16bit("resources/textures/1x/gamepad_ui.png", 0, 0);
    if (tex_gamepad_ui < 0) return false;

    game_draw_loading_text("Loading Tarots.png", COLOR_WHITE, COLOR_BLACK);
    struct Image tarots_image = graphics_load_image_from_archive("resources/textures/1x/Tarots.png");
    if (tarots_image.data == NULL) return false;
    for(int i = 0; i < 2; i++)
    {
        for(int j = 0; j < 2; j++)
        {
            DEBUG_PRINTF("Loading Tarots (%d; %d)\n", i, j);
            sprintf(str, "Creating tarots texture %d", i*2+j);
            game_draw_loading_text(str, COLOR_WHITE, COLOR_BLACK);
            tex_tarots[i][j] = graphics_load_texture_from_image_16bit(&tarots_image, i * (TEXTURE_CARD_WIDTH + 2) * 7, j * (TEXTURE_CARD_HEIGHT + 2) * 5);
        }
    }
    graphics_destroy_image(&tarots_image);

    tex_editions = graphics_load_texture_16bit("editions.png", 0, 0);
    if (tex_editions < 0) return false;

    struct Image boosters_image = graphics_load_image_from_archive("resources/textures/1x/boosters.png");
    if (boosters_image.data == NULL) return false;
    for(int j = 0; j < 2; j++)
    {
        DEBUG_PRINTF("Loading boosters (%d)\n", j);
        sprintf(str, "Creating boosters texture %d", j);
        game_draw_loading_text(str, COLOR_WHITE, COLOR_BLACK);
        tex_boosters[j] = graphics_load_texture_from_image_16bit(&boosters_image, 0, j * (TEXTURE_CARD_HEIGHT + 2) * 5);
    }
    graphics_destroy_image(&boosters_image);

    struct Image blind_chips_image = graphics_load_image_from_archive("resources/textures/1x/BlindChips.png");
    if (blind_chips_image.data == NULL) return false;
    for(int i = 0; i < 2; i++)
    {
        for(int j = 0; j < 3; j++)
        {
            DEBUG_PRINTF("Loading blind chips (%d; %d)\n", i, j);
            sprintf(str, "Creating blind chips texture %d", i*3+j);
            game_draw_loading_text(str, COLOR_WHITE, COLOR_BLACK);
            tex_blind_chips[i][j] = graphics_load_texture_from_image_16bit(&blind_chips_image, i * (BLIND_CHIP_WIDTH + 2) * 15, j * (BLIND_CHIP_HEIGHT + 2) * 15);
        }
    }

    graphics_destroy_image(&blind_chips_image);

    tex_shop = graphics_load_texture_from_archive_16bit("resources/textures/1x/ShopSignAnimation.png", 0, 0);
    if (tex_shop < 0) return false;

    tex_ui_assets = graphics_load_texture_from_archive_16bit("resources/textures/1x/ui_assets.png", 0, 0);
    if (tex_ui_assets < 0) return false;

    // Vouchers.png is 9 columns wide: columns 0-6 and 7-8 go to two textures like Jokers.png.
    game_draw_loading_text("Loading Vouchers.png", COLOR_WHITE, COLOR_BLACK);
    struct Image vouchers_image = graphics_load_image_from_archive("resources/textures/1x/Vouchers.png");
    if (vouchers_image.data == NULL) return false;
    for (int i = 0; i < 2; i++)
    {
        tex_vouchers[i] = graphics_load_texture_from_image_16bit(&vouchers_image, i * (TEXTURE_CARD_WIDTH + 2) * 7, 0);
    }
    graphics_destroy_image(&vouchers_image);
    if (tex_vouchers[0] < 0 || tex_vouchers[1] < 0) return false;

    game_draw_loading_text("Loading tags, stickers, stake chips", COLOR_WHITE, COLOR_BLACK);
    if ((tex_tags = graphics_load_texture_from_archive_16bit("resources/textures/1x/tags.png", 0, 0)) < 0) return false;
    if ((tex_stickers = graphics_load_texture_from_archive_16bit("resources/textures/1x/stickers.png", 0, 0)) < 0) return false;
    if ((tex_stake_chips = graphics_load_texture_from_archive_16bit("resources/textures/1x/chips.png", 0, 0)) < 0) return false;

    game_draw_loading_text("Loading m6x11plus.ttf", COLOR_WHITE, COLOR_BLACK);
    // m6x11plus is pixel-exact only at its 16px grid, so the real game's single UI font
    // replaces both bitmap fonts (they stay for the boot log, before the archive is open).
    if ((font_big = graphics_load_ttf_font_from_archive("resources/fonts/m6x11plus.ttf", 16.0f, true)) < 0) return false;
    font_small = font_big;
    if ((font_huge = graphics_load_scaled_font(font_big, 2)) < 0) return false;

    if (!draw_ui_init()) return false;

    sceKernelDcacheWritebackInvalidateAll();

    return true;
}

float g_loading_text_y = 0.0f;

void game_draw_clear_loading(uint32_t color)
{
    graphics_clear_loading_text(color);

    // Credits, bottom-right, one two-line block per developer (6 px per character).
    graphics_show_loading_text(font_loading, "Port by S\x82rgio Vieira", SCREEN_WIDTH - 126.0f, SCREEN_HEIGHT - 48.0f, 1.0f, COLOR_LIGHT_GREY, false, COLOR_BLACK);
    graphics_show_loading_text(font_loading, "https://github.com/internalregister", SCREEN_WIDTH - 210.0f, SCREEN_HEIGHT - 40.0f, 1.0f, COLOR_LIGHT_GREY, false, COLOR_BLACK);

    graphics_show_loading_text(font_loading, "Fork by Onseshigo", SCREEN_WIDTH - 102.0f, SCREEN_HEIGHT - 32.0f, 1.0f, COLOR_LIGHT_GREY, false, COLOR_BLACK);
    graphics_show_loading_text(font_loading, "https://github.com/onseshigo", SCREEN_WIDTH - 168.0f, SCREEN_HEIGHT - 24.0f, 1.0f, COLOR_LIGHT_GREY, false, COLOR_BLACK);

    graphics_show_loading_text(font_loading, "Fork by akshatgokul", SCREEN_WIDTH - 114.0f, SCREEN_HEIGHT - 16.0f, 1.0f, COLOR_LIGHT_GREY, false, COLOR_BLACK);
    graphics_show_loading_text(font_loading, "https://github.com/akshatgokul", SCREEN_WIDTH - 180.0f, SCREEN_HEIGHT - 8.0f, 1.0f, COLOR_LIGHT_GREY, false, COLOR_BLACK);
}

void game_draw_loading_text(const char *text, uint32_t color, uint32_t back_color)
{
    if (g_loading_text_y == 0.0f) game_draw_clear_loading(back_color);
    graphics_show_loading_text(font_loading, text, 0, g_loading_text_y, 1.0f, color, false, COLOR_BLACK);
    g_loading_text_y += 8.0f;
    if (g_loading_text_y >= SCREEN_HEIGHT) g_loading_text_y = 0.0f;
}

// Translucent dark well behind card areas (joker row, consumables, hand, shop slots).
#define AREA_COLOR  0x48000000

// Modal panel: dark slate body with a lighter rim and a drop shadow.
static void game_draw_panel(float x, float y, float w, float h)
{
    draw_ui_rect(x + 2.0f, y + 4.0f, w, h, 5.0f, UI_SHADOW);
    draw_ui_rect(x, y, w, h, 5.0f, UI_L_BLACK);
    draw_ui_rect(x + 2.0f, y + 2.0f, w - 4.0f, h - 4.0f, 4.0f, UI_BLACK);
}

#define DRAW_LEFT_INFO_WIDTH 98

// Big numbers (UI_definitions scale 0.8+): the 2x face when the text fits max_w, else 1x.
static void game_draw_number(const char *text, float cx, float cy, float max_w, uint32_t color)
{
    int font = graphics_get_text_width(font_huge, text) <= max_w ? font_huge : font_big;
    graphics_draw_text_center(font, text, cx, cy, 1.0f, color);
}

// "Label ....... [value]" row used by the end-of-run stats.
static void game_draw_stat_row(float x, float y, float w, const char *label, const char *value, uint32_t value_color)
{
    draw_ui_rect(x, y - 6.0f, w, 18.0f, 3.0f, ui_darken(UI_BLACK, 0.2f));
    graphics_draw_text(font_small, label, x + 5.0f, y - 2.5f, 1.0f, COLOR_WHITE);
    float vw = MAX(graphics_get_text_width(font_big, value) + 10.0f, 30.0f);
    draw_ui_rect(x + w - vw - 2.0f, y - 4.0f, vw, 14.0f, 3.0f, UI_L_BLACK);
    graphics_draw_text_center(font_big, value, x + w - 2.0f - vw / 2.0f, y + 3.0f, 1.0f, value_color);
}

// Cash-out amounts read as a row of $ like the real round evaluation, right-aligned at `right`.
static void game_draw_cash_out_money(float right, float y, int amount)
{
    char str[16];
    if (amount <= 8)
    {
        memset(str, '$', amount);
        str[amount] = '\0';
    }
    else
    {
        sprintf(str, "$%d", amount);
    }
    graphics_draw_text(font_big, str, right - graphics_get_text_width(font_big, str), y, 1.0f, UI_MONEY);
}

#define HINT_BODY_TOP       20.0f
#define HINT_LINE_HEIGHT    13.0f
#define HINT_BADGE_HEIGHT   17.0f

static float game_hint_height(int line_count, int rarity, int compat)
{
    float body_height = HINT_LINE_HEIGHT * line_count + 6.0f + (compat >= 0 ? HINT_BADGE_HEIGHT + 2.0f : 0.0f);
    return HINT_BODY_TOP + body_height + 4.0f + (rarity >= 0 ? HINT_BADGE_HEIGHT : 0.0f);
}

// Tooltip in the style of the real detailed tooltip: dark box with the title, white rounded
// body with dark text, optional Blueprint/Brainstorm compatibility box at the foot of the body
// (compat < 0: none) and rarity badge (rarity < 0: none). Sized to the widest line.
static void game_draw_hint(struct DrawObject *draw, float top, const char *title, const char *lines[], int line_count, void *item, int rarity, int compat)
{
    float width = CARD_HINT_WIDTH;
    float title_width = graphics_get_text_width(font_big, title) + 14.0f;
    if (title_width > width) width = title_width;
    for (int i = 0; i < line_count; i++)
    {
        float w = graphics_get_formatted_text_width(font_small, lines[i], item) + 14.0f;
        if (w > width) width = w;
    }
    float body_height = HINT_LINE_HEIGHT * line_count + 6.0f + (compat >= 0 ? HINT_BADGE_HEIGHT + 2.0f : 0.0f);
    float height = HINT_BODY_TOP + body_height + 4.0f + (rarity >= 0 ? HINT_BADGE_HEIGHT : 0.0f);
    // Keep play-area tooltips clear of the left HUD (Chips x Mult well); Deck Info has no HUD.
    float min_left = (g_game_state.sub_stage == GAME_SUBSTAGE_DECK_INFO) ? 42.0f : (DRAW_LEFT_INFO_WIDTH + 4.0f);
    float left = CLAMP(draw->x + CARD_WIDTH / 2.0f - width / 2.0f, min_left, SCREEN_WIDTH - width - 2.0f);
    top = CLAMP(top, 2.0f, SCREEN_HEIGHT - height - 4.0f);
    float center = left + width / 2.0f;

    draw_ui_rect(left + 1.0f, top + 3.0f, width, height, 4.0f, UI_SHADOW);
    draw_ui_rect(left, top, width, height, 4.0f, UI_L_BLACK);
    draw_ui_rect(left + 1.0f, top + 1.0f, width - 2.0f, height - 2.0f, 4.0f, UI_BLACK);
    graphics_draw_text_center(font_big, title, center, top + 10.0f, 1.0f, COLOR_WHITE);

    draw_ui_rect(left + 3.0f, top + HINT_BODY_TOP, width - 6.0f, body_height, 3.0f, COLOR_WHITE);
    for (int i = 0; i < line_count; i++)
    {
        graphics_draw_text_formatted_center(font_small, lines[i], item, center, top + HINT_BODY_TOP + 3.0f + HINT_LINE_HEIGHT / 2.0f + HINT_LINE_HEIGHT * i, 1.0f, UI_TEXT_DARK);
    }

    if (compat >= 0)
    {
        // G.FUNCS.blueprint_compat: localized k_compatible / k_incompatible on a JOKER_GREY-mixed box
        const char *text = compat ? "compatible" : "incompatible";
        float badge_w = graphics_get_text_width(font_small, text) + 12.0f;
        float badge_y = top + HINT_BODY_TOP + body_height - HINT_BADGE_HEIGHT + 1.0f;
        draw_ui_rect(center - badge_w / 2.0f, badge_y, badge_w, 13.0f, 3.0f, ui_mix(compat ? UI_GREEN : UI_RED, UI_JOKER_GREY, 0.8f));
        graphics_draw_text_center(font_small, text, center, badge_y + 6.5f, 1.0f, COLOR_WHITE);
    }

    if (rarity >= 0)
    {
        static const char *names[JOKER_RARITY_COUNT] = { "Common", "Uncommon", "Rare", "Legendary" };
        static const uint32_t colors[JOKER_RARITY_COUNT] = { UI_BLUE, UI_GREEN, UI_RED, UI_PURPLE };
        float badge_w = graphics_get_text_width(font_small, names[rarity]) + 16.0f;
        float badge_y = top + HINT_BODY_TOP + body_height + 2.0f;
        draw_ui_box(center - badge_w / 2.0f, badge_y, badge_w, 13.0f, colors[rarity]);
        graphics_draw_text_center(font_small, names[rarity], center, badge_y + 6.5f, 1.0f, COLOR_WHITE);
    }
}

// Card:hover only builds a popup for cards facing front.
void game_draw_card_hint(struct Card *card)
{
    if (card->face_down) return;

    const char *lines[4];
    char line_buf[2][32];
    int line_count = 0;

    if (card->debuffed)
    {
        // debuffed_playing_card (en-us.lua) replaces the card's own description
        lines[line_count++] = "Scores no chips";
        lines[line_count++] = "and all abilities";
        lines[line_count++] = "are disabled";
    }
    else
    {
        sprintf(line_buf[0], "#3+%d#- chips", game_util_get_card_original_chips(card));
        lines[line_count++] = line_buf[0];
        if (card->extra_chips > 0)
        {
            sprintf(line_buf[1], "#3+%d#- extra chips", card->extra_chips);
            lines[line_count++] = line_buf[1];
        }
        if (card->enhancement != CARD_ENHANCEMENT_NONE && card->enhancement != CARD_ENHANCEMENT_STONE) lines[line_count++] = g_enhancement_hint[card->enhancement];
        if (card->edition != CARD_EDITION_BASE) lines[line_count++] = g_edition_hint[card->edition];
    }

    char name[64];
    game_set_card_name(card, name);
    float height = game_hint_height(line_count, -1, -1);
    float top = card->draw.y - height - 6.0f;
    if (top < 4.0f) top = card->draw.y + CARD_HEIGHT + 6.0f;
    game_draw_hint(&card->draw, top, name, lines, line_count, NULL, -1, -1);
}

void game_draw_joker_hint(struct Joker *joker)
{
    if (joker->face_down) return;

    const char *lines[HINT_JOKER_TYPE_LENGTH + 4];
    char perish_line[32];
    int line_count = 0;
    if (joker->debuffed)
    {
        // debuffed_default (en-us.lua)
        lines[line_count++] = "All abilities";
        lines[line_count++] = "are disabled";
    }
    else
    {
        for (int i = 0; i < HINT_JOKER_TYPE_LENGTH; i++)
        {
            if (g_joker_types[joker->type].hint_lines[i][0] != '\0') line_count = i + 1;
        }
        for (int i = 0; i < line_count; i++) lines[i] = g_joker_types[joker->type].hint_lines[i];
    }
    if (joker->edition != CARD_EDITION_BASE) lines[line_count++] = g_edition_hint[joker->edition];
    // Sticker info boxes (en-us.lua eternal / perishable / rental), one line each.
    if (joker->eternal) lines[line_count++] = "#5Eternal#-: can't be sold";
    if (joker->perishable)
    {
        sprintf(perish_line, "#5Perishable#-: %d rounds left", joker->perish_tally);
        lines[line_count++] = perish_line;
    }
    if (joker->rental) lines[line_count++] = "#5Rental#-: lose #4$3#- per round";

    // Compatibility only means something for a copy joker in the owned joker row.
    int compat = -1;
    long index = joker - g_game_state.jokers.jokers;
    if ((joker->type == JOKER_TYPE_BLUEPRINT || joker->type == JOKER_TYPE_BRAINSTORM) && index >= 0 && index < g_game_state.jokers.joker_count)
    {
        compat = joker_is_copy_compatible(g_game_state.jokers.jokers, g_game_state.jokers.joker_count, (int)index);
    }

    float height = game_hint_height(line_count, g_joker_types[joker->type].rarity, compat);
    float top = joker->draw.y + CARD_HEIGHT + 6.0f;
    if (top + height > SCREEN_HEIGHT - 2.0f) top = joker->draw.y - height - 6.0f;
    game_draw_hint(&joker->draw, top, g_joker_types[joker->type].name, lines, line_count, (void*)joker, g_joker_types[joker->type].rarity, compat);
}

void game_draw_tarot_hint(struct Tarot *tarot)
{
    const char *lines[HINT_TAROT_TYPE_LENGTH];
    int line_count = 0;
    for (int i = 0; i < HINT_TAROT_TYPE_LENGTH; i++)
    {
        if (g_tarot_types[tarot->type].hint_lines[i][0] != '\0') line_count = i + 1;
    }
    for (int i = 0; i < line_count; i++) lines[i] = g_tarot_types[tarot->type].hint_lines[i];

    float height = game_hint_height(line_count, -1, -1);
    float top = tarot->draw.y + CARD_HEIGHT + 6.0f;
    if (top + height > SCREEN_HEIGHT - 2.0f) top = tarot->draw.y - height - 6.0f;
    game_draw_hint(&tarot->draw, top, g_tarot_types[tarot->type].name, lines, line_count, (void*)tarot, -1, -1);
}

void game_draw_spectral_hint(struct Spectral *spectral)
{
    struct SpectralType *spectral_type = &g_spectral_types[spectral->type];
    const char *lines[HINT_SPECTRAL_TYPE_LENGTH];
    int line_count = 0;
    for (int i = 0; i < HINT_SPECTRAL_TYPE_LENGTH; i++)
    {
        if (spectral_type->hint_lines[i][0] != '\0') line_count = i + 1;
    }
    for (int i = 0; i < line_count; i++) lines[i] = spectral_type->hint_lines[i];

    float height = game_hint_height(line_count, -1, -1);
    float top = spectral->draw.y + CARD_HEIGHT + 6.0f;
    if (top + height > SCREEN_HEIGHT - 2.0f) top = spectral->draw.y - height - 6.0f;
    game_draw_hint(&spectral->draw, top, spectral_type->name, lines, line_count, (void*)spectral, -1, -1);
}

void game_draw_planet_hint(struct Planet *planet)
{
    struct PlanetType *planet_type = &(g_planet_types[planet->type]);
    char line_buf[4][32];
    const char *lines[4] = { line_buf[0], line_buf[1], line_buf[2], line_buf[3] };
    sprintf(line_buf[0], "[lvl.%d] Level Up", g_game_state.poker_hand_level[planet_type->poker_hand]);
    sprintf(line_buf[1], "#5%s", g_poker_hand_names[planet_type->poker_hand]);
    sprintf(line_buf[2], "#2+%d#- Mult and", planet_type->mult);
    sprintf(line_buf[3], "#3+%d#- chips", planet_type->chips);

    float height = game_hint_height(4, -1, -1);
    float top = planet->draw.y + CARD_HEIGHT + 6.0f;
    if (top + height > SCREEN_HEIGHT - 2.0f) top = planet->draw.y - height - 6.0f;
    game_draw_hint(&planet->draw, top, planet_type->name, lines, 4, (void*)planet, -1, -1);
}

void game_draw_booster_hint(struct BoosterPack *booster)
{
    struct BoosterPackType *booster_type = &(g_booster_types[booster->type][booster->size][booster->image]);
    const char *lines[HINT_BOOSTER_TYPE_LENGTH];
    int line_count = 0;
    for (int i = 0; i < HINT_BOOSTER_TYPE_LENGTH; i++)
    {
        if (booster_type->hint_lines[i][0] != '\0') line_count = i + 1;
    }
    for (int i = 0; i < line_count; i++) lines[i] = booster_type->hint_lines[i];

    float height = game_hint_height(line_count, -1, -1);
    float top = booster->draw.y - height - 18.0f;
    if (top < 4.0f) top = booster->draw.y + BOOSTER_HEIGHT + 6.0f;
    game_draw_hint(&booster->draw, top, booster_type->name, lines, line_count, NULL, -1, -1);
}

bool g_freeze_cards = false;

float sin_table[256] = {
 0.0000000f,  0.0245412f,  0.0490677f,  0.0735646f,  0.0980171f,  0.1224107f,  0.1467305f,  0.1709619f,
 0.1950903f,  0.2191012f,  0.2429802f,  0.2667128f,  0.2902847f,  0.3136818f,  0.3368898f,  0.3598951f,
 0.3826835f,  0.4052413f,  0.4275551f,  0.4496113f,  0.4713967f,  0.4928982f,  0.5141027f,  0.5349976f,
 0.5555702f,  0.5758082f,  0.5956993f,  0.6152316f,  0.6343933f,  0.6531729f,  0.6715590f,  0.6895406f,
 0.7071068f,  0.7242470f,  0.7409511f,  0.7572088f,  0.7730104f,  0.7883464f,  0.8032075f,  0.8175848f,
 0.8314696f,  0.8448536f,  0.8577286f,  0.8700870f,  0.8819212f,  0.8932243f,  0.9039893f,  0.9142098f,
 0.9238795f,  0.9329928f,  0.9415441f,  0.9495282f,  0.9569404f,  0.9637761f,  0.9700313f,  0.9757021f,
 0.9807853f,  0.9852777f,  0.9891765f,  0.9924796f,  0.9951847f,  0.9972904f,  0.9987954f,  0.9996988f,
 1.0000000f,  0.9996988f,  0.9987954f,  0.9972904f,  0.9951847f,  0.9924795f,  0.9891765f,  0.9852777f,
 0.9807853f,  0.9757022f,  0.9700313f,  0.9637761f,  0.9569403f,  0.9495282f,  0.9415441f,  0.9329928f,
 0.9238796f,  0.9142097f,  0.9039893f,  0.8932243f,  0.8819213f,  0.8700870f,  0.8577286f,  0.8448535f,
 0.8314697f,  0.8175848f,  0.8032075f,  0.7883465f,  0.7730105f,  0.7572088f,  0.7409511f,  0.7242471f,
 0.7071068f,  0.6895405f,  0.6715590f,  0.6531729f,  0.6343933f,  0.6152315f,  0.5956994f,  0.5758082f,
 0.5555702f,  0.5349977f,  0.5141028f,  0.4928981f,  0.4713968f,  0.4496114f,  0.4275551f,  0.4052412f,
 0.3826835f,  0.3598951f,  0.3368898f,  0.3136818f,  0.2902847f,  0.2667127f,  0.2429801f,  0.2191013f,
 0.1950903f,  0.1709618f,  0.1467306f,  0.1224107f,  0.0980171f,  0.0735644f,  0.0490677f,  0.0245412f,
-0.0000001f, -0.0245411f, -0.0490677f, -0.0735646f, -0.0980170f, -0.1224106f, -0.1467305f, -0.1709620f,
-0.1950902f, -0.2191012f, -0.2429802f, -0.2667127f, -0.2902847f, -0.3136818f, -0.3368900f, -0.3598950f,
-0.3826834f, -0.4052414f, -0.4275550f, -0.4496113f, -0.4713968f, -0.4928983f, -0.5141027f, -0.5349976f,
-0.5555703f, -0.5758081f, -0.5956993f, -0.6152316f, -0.6343932f, -0.6531728f, -0.6715590f, -0.6895406f,
-0.7071067f, -0.7242471f, -0.7409512f, -0.7572088f, -0.7730104f, -0.7883465f, -0.8032076f, -0.8175849f,
-0.8314695f, -0.8448535f, -0.8577285f, -0.8700870f, -0.8819213f, -0.8932244f, -0.9039894f, -0.9142097f,
-0.9238795f, -0.9329928f, -0.9415441f, -0.9495282f, -0.9569404f, -0.9637761f, -0.9700312f, -0.9757021f,
-0.9807853f, -0.9852777f, -0.9891765f, -0.9924796f, -0.9951847f, -0.9972904f, -0.9987954f, -0.9996988f,
-1.0000000f, -0.9996988f, -0.9987954f, -0.9972904f, -0.9951847f, -0.9924796f, -0.9891765f, -0.9852777f,
-0.9807853f, -0.9757021f, -0.9700312f, -0.9637761f, -0.9569404f, -0.9495282f, -0.9415441f, -0.9329928f,
-0.9238794f, -0.9142098f, -0.9039894f, -0.8932244f, -0.8819213f, -0.8700870f, -0.8577285f, -0.8448535f,
-0.8314697f, -0.8175849f, -0.8032076f, -0.7883464f, -0.7730104f, -0.7572088f, -0.7409510f, -0.7242472f,
-0.7071069f, -0.6895406f, -0.6715590f, -0.6531728f, -0.6343932f, -0.6152315f, -0.5956995f, -0.5758083f,
-0.5555703f, -0.5349976f, -0.5141027f, -0.4928981f, -0.4713965f, -0.4496115f, -0.4275552f, -0.4052414f,
-0.3826834f, -0.3598950f, -0.3368897f, -0.3136815f, -0.2902848f, -0.2667129f, -0.2429802f, -0.2191012f,
-0.1950902f, -0.1709617f, -0.1467302f, -0.1224108f, -0.0980172f, -0.0735646f, -0.0490676f, -0.0245411f
};

float cos_table[256] = {
 1.0000000f,  0.9996988f,  0.9987954f,  0.9972904f,  0.9951847f,  0.9924796f,  0.9891765f,  0.9852777f,
 0.9807853f,  0.9757021f,  0.9700313f,  0.9637761f,  0.9569404f,  0.9495282f,  0.9415441f,  0.9329928f,
 0.9238795f,  0.9142098f,  0.9039893f,  0.8932243f,  0.8819213f,  0.8700870f,  0.8577286f,  0.8448536f,
 0.8314696f,  0.8175848f,  0.8032075f,  0.7883465f,  0.7730105f,  0.7572088f,  0.7409511f,  0.7242471f,
 0.7071068f,  0.6895406f,  0.6715590f,  0.6531729f,  0.6343933f,  0.6152316f,  0.5956993f,  0.5758082f,
 0.5555702f,  0.5349976f,  0.5141028f,  0.4928982f,  0.4713968f,  0.4496113f,  0.4275551f,  0.4052413f,
 0.3826834f,  0.3598951f,  0.3368898f,  0.3136818f,  0.2902846f,  0.2667128f,  0.2429802f,  0.2191012f,
 0.1950904f,  0.1709619f,  0.1467305f,  0.1224106f,  0.0980171f,  0.0735646f,  0.0490676f,  0.0245413f,
-0.0000000f, -0.0245412f, -0.0490676f, -0.0735646f, -0.0980171f, -0.1224107f, -0.1467305f, -0.1709619f,
-0.1950903f, -0.2191012f, -0.2429802f, -0.2667127f, -0.2902847f, -0.3136817f, -0.3368898f, -0.3598951f,
-0.3826834f, -0.4052413f, -0.4275551f, -0.4496114f, -0.4713966f, -0.4928982f, -0.5141028f, -0.5349977f,
-0.5555702f, -0.5758082f, -0.5956994f, -0.6152315f, -0.6343933f, -0.6531729f, -0.6715590f, -0.6895405f,
-0.7071068f, -0.7242472f, -0.7409511f, -0.7572088f, -0.7730105f, -0.7883465f, -0.8032075f, -0.8175848f,
-0.8314697f, -0.8448535f, -0.8577286f, -0.8700870f, -0.8819212f, -0.8932243f, -0.9039893f, -0.9142098f,
-0.9238795f, -0.9329928f, -0.9415441f, -0.9495282f, -0.9569404f, -0.9637761f, -0.9700313f, -0.9757021f,
-0.9807853f, -0.9852777f, -0.9891765f, -0.9924795f, -0.9951847f, -0.9972905f, -0.9987954f, -0.9996988f,
-1.0000000f, -0.9996988f, -0.9987954f, -0.9972904f, -0.9951847f, -0.9924796f, -0.9891765f, -0.9852777f,
-0.9807853f, -0.9757021f, -0.9700313f, -0.9637761f, -0.9569404f, -0.9495282f, -0.9415441f, -0.9329928f,
-0.9238795f, -0.9142097f, -0.9039893f, -0.8932243f, -0.8819212f, -0.8700869f, -0.8577287f, -0.8448536f,
-0.8314695f, -0.8175849f, -0.8032075f, -0.7883464f, -0.7730106f, -0.7572089f, -0.7409511f, -0.7242470f,
-0.7071068f, -0.6895406f, -0.6715589f, -0.6531729f, -0.6343933f, -0.6152316f, -0.5956992f, -0.5758080f,
-0.5555704f, -0.5349978f, -0.5141028f, -0.4928982f, -0.4713967f, -0.4496112f, -0.4275549f, -0.4052415f,
-0.3826836f, -0.3598951f, -0.3368899f, -0.3136817f, -0.2902845f, -0.2667126f, -0.2429804f, -0.2191014f,
-0.1950904f, -0.1709619f, -0.1467304f, -0.1224105f, -0.0980169f, -0.0735648f, -0.0490678f, -0.0245413f,
 0.0000000f,  0.0245413f,  0.0490678f,  0.0735648f,  0.0980170f,  0.1224106f,  0.1467304f,  0.1709619f,
 0.1950904f,  0.2191014f,  0.2429804f,  0.2667126f,  0.2902846f,  0.3136817f,  0.3368899f,  0.3598951f,
 0.3826836f,  0.4052411f,  0.4275549f,  0.4496112f,  0.4713967f,  0.4928982f,  0.5141028f,  0.5349978f,
 0.5555701f,  0.5758080f,  0.5956993f,  0.6152316f,  0.6343933f,  0.6531729f,  0.6715591f,  0.6895404f,
 0.7071066f,  0.7242470f,  0.7409511f,  0.7572089f,  0.7730106f,  0.7883465f,  0.8032074f,  0.8175848f,
 0.8314696f,  0.8448536f,  0.8577287f,  0.8700871f,  0.8819214f,  0.8932242f,  0.9039893f,  0.9142097f,
 0.9238796f,  0.9329928f,  0.9415441f,  0.9495283f,  0.9569403f,  0.9637761f,  0.9700313f,  0.9757021f,
 0.9807853f,  0.9852777f,  0.9891766f,  0.9924795f,  0.9951847f,  0.9972904f,  0.9987954f,  0.9996988f
};

void game_draw_get_oscillating_position(struct DrawObject *draw, float *x, float *y)
{
    *x = draw->x;
    *y = draw->y;

    if (g_settings.move_cards && !g_freeze_cards)
    {
        float t = (float)(g_time + draw->r) / 40.0f;
        float t2 = t / (2 * M_PI);
        int t3 = (t2 - (float)((int)t2)) * 256;
        t3 = CLAMP(t3, 0, 255);
        *x = draw->x + cos_table[t3] * 1.0f;
        *y = draw->y + sin_table[t3] * 1.1f;
    }
}

#define CARD_SHADOW_COLOR   0x60000000

// Balatro's card shadow: the card's own silhouette in translucent black, pushed down and away
// from the screen centre (the parallax of the real shadow). Caller binds the sprite's texture.
static void game_draw_sprite_shadow(float x, float y, float w, float h, int u, int v, float angle)
{
    float dx = (x + w / 2.0f - SCREEN_WIDTH / 2.0f) * 0.015f;
    graphics_draw_rotated_quad(x + dx, y + 3.0f, w, h, u, v, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, CARD_SHADOW_COLOR, angle);
}

// debuff.fs keeps 70% of the sprite and lays a 30% desaturated, darkened copy over it; on the
// PSP the vertex colour does the darkening and draw_ui_debuff_overlay adds the red X.
#define DEBUFF_TINT 0xFFA0A0A0

// The selected deck's Back sprite in Enhancers.png (game.lua P_CENTERS b_* pos). Binds tex_enhancers.
static void game_bind_deck_back(int *u, int *v)
{
    const struct DeckDef *deck = &g_deck_defs[CLAMP(g_game_state.selected_deck, 0, DECK_TYPE_COUNT - 1)];
    *u = 1 + deck->u * (TEXTURE_CARD_WIDTH + 2);
    *v = 1 + deck->v * (TEXTURE_CARD_HEIGHT + 2);
    graphics_set_texture(tex_enhancers, GRAPHICS_TEXTURE_FILTER_LINEAR);
}

// Face-down cards and jokers show the deck back (the draw pile's sprite).
static void game_draw_card_back(float x, float y, float w, float h, float angle)
{
    int u, v;
    game_bind_deck_back(&u, &v);
    game_draw_sprite_shadow(x, y, w, h, u, v, angle);
    graphics_draw_rotated_quad(x, y, w, h, u, v, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, COLOR_WHITE, angle);
}

#define TAG_SPRITE_SIZE     34
#define STAKE_SPRITE_SIZE   29

static void game_draw_tag_icon(int type, float x, float y, float size, uint32_t tint)
{
    const struct TagDef *tag = &g_tag_defs[type];
    graphics_set_texture(tex_tags, GRAPHICS_TEXTURE_FILTER_LINEAR);
    graphics_draw_quad(x, y, size, size, tag->u * TAG_SPRITE_SIZE, tag->v * TAG_SPRITE_SIZE, TAG_SPRITE_SIZE, TAG_SPRITE_SIZE, tint);
}

// get_stake_sprite: chips.png, G.P_STAKES pos (Black and Blue swap columns in the atlas).
static void game_draw_stake_chip(int stake, float x, float y, float size)
{
    static const struct TexCoords pos[STAKE_COUNT] = { {0, 0}, {1, 0}, {2, 0}, {4, 0}, {3, 0}, {0, 1}, {1, 1}, {2, 1} };
    stake = CLAMP(stake, 0, STAKE_COUNT - 1);
    graphics_set_texture(tex_stake_chips, GRAPHICS_TEXTURE_FILTER_LINEAR);
    graphics_draw_quad(x, y, size, size, pos[stake].x * STAKE_SPRITE_SIZE, pos[stake].y * STAKE_SPRITE_SIZE, STAKE_SPRITE_SIZE, STAKE_SPRITE_SIZE, COLOR_WHITE);
}

// Voucher sprite from the two Vouchers.png textures (columns 0-6 / 7-8). Returns the texture
// coordinates of the sprite after binding its texture.
static void game_bind_voucher(int type, int *u, int *v)
{
    const struct VoucherDef *def = &g_voucher_defs[type];
    int tex_x = def->u / 7;
    *u = 1 + (def->u - tex_x * 7) * (TEXTURE_CARD_WIDTH + 2);
    *v = 1 + def->v * (TEXTURE_CARD_HEIGHT + 2);
    graphics_set_texture(tex_vouchers[tex_x], GRAPHICS_TEXTURE_FILTER_LINEAR);
}

// Negative edition: inverted colours where the sprite is opaque.
static void game_draw_negative_begin()
{
    graphics_flush_quads();
    sceGuEnable(GU_COLOR_LOGIC_OP);
    sceGuLogicalOp(GU_COPY_INVERTED);
    sceGuEnable(GU_ALPHA_TEST);
    sceGuAlphaFunc(GU_GREATER, 0, 0xFF);
}

static void game_draw_negative_end()
{
    graphics_flush_quads();
    sceGuDisable(GU_ALPHA_TEST);
    sceGuDisable(GU_COLOR_LOGIC_OP);
}

// Cerulean Bell: the forced card cannot be deselected, so it carries a pill in the boss's colour.
static void game_draw_forced_badge(float x, float y, float w)
{
    const char *text = "Forced";
    static float bw = 0.0f;
    if (bw == 0.0f) bw = graphics_get_text_width(font_small, text) + 10.0f;
    draw_ui_box(x + (w - bw) / 2.0f, y - 8.0f, bw, 14.0f, g_blind_types[GAME_BLIND_CERULEAN_BELL].color);
    graphics_draw_text_center(font_small, text, x + w / 2.0f, y - 1.0f, 1.0f, COLOR_WHITE);
}

void game_draw_card(struct Card *card, struct DrawObject *draw_override)
{
    struct DrawObject *draw = &card->draw;
    if (draw_override != NULL)
    {
        draw = draw_override;
    }

    float x, y;
    game_draw_get_oscillating_position(draw, &x, &y);

    x -= ((CARD_WIDTH * draw->scale) - CARD_WIDTH) / 2.0f;
    y -= ((CARD_HEIGHT * draw->scale) - CARD_HEIGHT) / 2.0f;
    float w = CARD_WIDTH * draw->scale;
    float h = CARD_HEIGHT * draw->scale;
    // Pure render-time tilt: never written back into game state
    // (writing card->draw.angle here broke replay determinism and
    // deck-info rendering).
    float angle = -(SCREEN_WIDTH/2-x)/2000.0f;

    if (card->face_down)
    {
        game_draw_card_back(x, y, w, h, angle);
    }
    else
    {
        uint32_t tint = card->debuffed ? DEBUFF_TINT : COLOR_WHITE;
        graphics_set_texture(tex_enhancers, GRAPHICS_TEXTURE_FILTER_LINEAR);
        game_draw_sprite_shadow(x, y, w, h, g_enhancement_tex_coords[card->enhancement].x, g_enhancement_tex_coords[card->enhancement].y, angle);
        graphics_draw_rotated_quad(x, y, w, h, g_enhancement_tex_coords[card->enhancement].x, g_enhancement_tex_coords[card->enhancement].y, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, tint, angle);

        if (card->enhancement != CARD_ENHANCEMENT_STONE)
        {
            if (card->rank < 7)
            {
                graphics_set_texture(tex_deck, GRAPHICS_TEXTURE_FILTER_LINEAR);
                graphics_draw_rotated_quad(x, y, w, h, 1 + (TEXTURE_CARD_WIDTH + 2) * card->rank, 1 + (TEXTURE_CARD_HEIGHT + 2) * card->suit, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, tint, angle);
            }
            else
            {
                graphics_set_texture(tex_deck2, GRAPHICS_TEXTURE_FILTER_LINEAR);
                graphics_draw_rotated_quad(x, y, w, h, 1 + (TEXTURE_CARD_WIDTH + 2) * (card->rank - 7), 1 + (TEXTURE_CARD_HEIGHT + 2) * card->suit, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, tint, angle);
            }
        }

        if (card->edition != CARD_EDITION_BASE && card->edition != CARD_EDITION_NEGATIVE)
        {
            graphics_set_texture(tex_editions, GRAPHICS_TEXTURE_FILTER_LINEAR);
            graphics_draw_rotated_quad(x, y, w, h, g_editions_tex_coords[card->edition].x, g_editions_tex_coords[card->edition].y, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, 0x7FFFFFFF, angle);
        }

        if (card->debuffed) draw_ui_debuff_overlay(x, y, w, h, angle);
    }

    if (card->draw.white_factor > 0.0f)
    {
        graphics_set_texture(tex_enhancers, GRAPHICS_TEXTURE_FILTER_LINEAR);
        uint32_t color = 0xFFFFFF | ((uint32_t)(255.0f * (card->draw.white_factor > 1.0f ? 1.0f : card->draw.white_factor))<<24);
        graphics_draw_rotated_quad(x, y, w, h, g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].x, g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].y, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, color, angle);
    }

    if (card->forced_selection) game_draw_forced_badge(x, y, w);
}

// G.C.ETERNAL from 1.0.0n globals.lua; PERISHABLE / RENTAL from 1.0.1o globals.lua.
#define UI_ETERNAL      UI_HEX(0xC75985)
#define UI_PERISHABLE   UI_HEX(0x4F5DA1)
#define UI_RENTAL       UI_HEX(0xB18F43)

static void game_draw_sticker_badge(float x, float y, const char *text, uint32_t color)
{
    float bw = graphics_get_text_width(font_small, text) + 8.0f;
    draw_ui_box(x, y, bw, 13.0f, color);
    graphics_draw_text_center(font_small, text, x + bw / 2.0f, y + 6.5f, 1.0f, COLOR_WHITE);
}

// Eternal is the sticker sprite (stickers.png 0,0, drawn over the whole card like the real
// shared sticker). 1.0.0n's atlas has no Perishable/Rental art, so those are badges in their
// 1.0.1o colours: rounds left, and the $3 rent.
static void game_draw_joker_stickers(struct Joker *joker, float x, float y, float w, float h)
{
    if (joker->eternal)
    {
        graphics_set_texture(tex_stickers, GRAPHICS_TEXTURE_FILTER_LINEAR);
        graphics_draw_rotated_quad(x, y, w, h, 1, 1, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, COLOR_WHITE, joker->draw.angle);
    }
    float by = y + 2.0f;
    char str[8];
    if (joker->perishable)
    {
        sprintf(str, "%d", joker->perish_tally);
        game_draw_sticker_badge(x + 2.0f, by, str, UI_PERISHABLE);
        by += 15.0f;
    }
    if (joker->rental)
    {
        sprintf(str, "$%d", STAKE_RENTAL_FEE);
        game_draw_sticker_badge(x + 2.0f, by, str, UI_RENTAL);
    }
}

void game_draw_joker(struct Joker *joker)
{
    int tex_joker_x, tex_joker_y = 0;
    struct JokerType *joker_type = &g_joker_types[joker->type];
    tex_joker_x = joker_type->u / 7;
    tex_joker_y = joker_type->v / 5;

    float x, y;
    game_draw_get_oscillating_position(&(joker->draw), &x, &y);

    x -= ((CARD_WIDTH * joker->draw.scale) - CARD_WIDTH) / 2.0f;
    y -= ((CARD_HEIGHT * joker->draw.scale) - CARD_HEIGHT) / 2.0f;
    float w = CARD_WIDTH * joker->draw.scale;
    float h = CARD_HEIGHT * joker->draw.scale;
    int u = 1 + (joker_type->u - tex_joker_x * 7) * (TEXTURE_CARD_WIDTH + 2);
    int v = 1 + (joker_type->v - tex_joker_y * 5) * (TEXTURE_CARD_HEIGHT + 2);

    if (joker->face_down)
    {
        game_draw_card_back(x, y, w, h, joker->draw.angle);
        return;
    }

    uint32_t tint = joker->debuffed ? DEBUFF_TINT : COLOR_WHITE;
    graphics_set_texture(tex_jokers[tex_joker_x][tex_joker_y], GRAPHICS_TEXTURE_FILTER_LINEAR);
    game_draw_sprite_shadow(x, y, w, h, u, v, joker->draw.angle);

    if (joker->edition == CARD_EDITION_NEGATIVE) game_draw_negative_begin();

    graphics_set_texture(tex_jokers[tex_joker_x][tex_joker_y], GRAPHICS_TEXTURE_FILTER_LINEAR);
    graphics_draw_rotated_quad(x, y, w, h, u, v, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, tint, joker->draw.angle);

    if (joker->type == JOKER_TYPE_HOLOGRAM)
    {
        tex_joker_x = 2 / 7;
        tex_joker_y = 9 / 5;
        graphics_set_texture(tex_jokers[tex_joker_x][tex_joker_y], GRAPHICS_TEXTURE_FILTER_LINEAR);
        graphics_draw_rotated_quad(
            x, y, w, h,
            1 + (2 - tex_joker_x * 7) * (TEXTURE_CARD_WIDTH + 2),
            1 + (9 - tex_joker_y * 5) * (TEXTURE_CARD_HEIGHT + 2),
            TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, tint, joker->draw.angle);
    }

    if (joker->edition == CARD_EDITION_NEGATIVE) game_draw_negative_end();

    if (joker->edition != CARD_EDITION_BASE && joker->edition != CARD_EDITION_NEGATIVE)
    {
        graphics_set_texture(tex_editions, GRAPHICS_TEXTURE_FILTER_LINEAR);
        graphics_draw_rotated_quad(x, y, w, h, g_editions_tex_coords[joker->edition].x, g_editions_tex_coords[joker->edition].y, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, 0x7FFFFFFF, joker->draw.angle);
    }

    if (joker->debuffed) draw_ui_debuff_overlay(x, y, w, h, joker->draw.angle);

    game_draw_joker_stickers(joker, x, y, w, h);
}

void game_draw_card_frame(struct DrawObject *draw)
{
    float card_x = draw->x, card_y = draw->y;
    graphics_set_no_texture();
    graphics_draw_quad(card_x - 3.0f, card_y - 3.0f, CARD_WIDTH + 6.0f, 2.0f, 0, 0, 0, 0, COLOR_WHITE);
    graphics_draw_quad(card_x - 3.0f, card_y - 3.0f, 2.0f, CARD_HEIGHT + 6.0f, 0, 0, 0, 0, COLOR_WHITE);
    graphics_draw_quad(card_x - 3.0f, card_y + CARD_HEIGHT + 1.0f, CARD_WIDTH + 6.0f, 2.0f, 0, 0, 0, 0, COLOR_WHITE);
    graphics_draw_quad(card_x + CARD_WIDTH + 1.0f, card_y - 3.0f, 2.0f, CARD_HEIGHT + 6.0f, 0, 0, 0, 0, COLOR_WHITE);
}

void game_draw_booster_frame(struct DrawObject *draw)
{
    float card_x = draw->x, card_y = draw->y;
    graphics_set_no_texture();
    graphics_draw_quad(card_x - 3.0f, card_y - 3.0f, BOOSTER_WIDTH + 6.0f, 2.0f, 0, 0, 0, 0, COLOR_WHITE);
    graphics_draw_quad(card_x - 3.0f, card_y - 3.0f, 2.0f, BOOSTER_HEIGHT + 6.0f, 0, 0, 0, 0, COLOR_WHITE);
    graphics_draw_quad(card_x - 3.0f, card_y + BOOSTER_HEIGHT + 1.0f, BOOSTER_WIDTH + 6.0f, 2.0f, 0, 0, 0, 0, COLOR_WHITE);
    graphics_draw_quad(card_x + BOOSTER_WIDTH + 1.0f, card_y - 3.0f, 2.0f, BOOSTER_HEIGHT + 6.0f, 0, 0, 0, 0, COLOR_WHITE);
}

void game_draw_item_button(struct DrawObject *draw, int gamepad_ui, char *text, char *text2, uint32_t button_color, bool left)
{
    float item_x = draw->x, item_y = draw->y;
    float tw = graphics_get_text_width(font_big, text);
    if (text2 != NULL) tw = MAX(tw, graphics_get_text_width(font_big, text2));
    float w = MAX(42.0f, tw + 10.0f);
    float x = left ? item_x - w - 2.0f : item_x + CARD_WIDTH + 2.0f;
    if (left && x < DRAW_LEFT_INFO_WIDTH + 2.0f) x = item_x + CARD_WIDTH + 2.0f;
    if (!left && x + w > SCREEN_WIDTH - 2.0f) x = SCREEN_WIDTH - w - 2.0f;
    float height = text2 != NULL ? 44.0f : 31.0f;
    float y = item_y + (CARD_HEIGHT - height) / 2.0f;
    draw_ui_button(x, y, w, height, button_color, false);
    graphics_set_texture(tex_gamepad_ui, GRAPHICS_TEXTURE_FILTER_LINEAR);
    graphics_draw_quad(x + w / 2.0f - 8.0f, y + 1.0f, 16.0f, 16.0f,
        g_gamepad_ui_text_coords[gamepad_ui].x,
        g_gamepad_ui_text_coords[gamepad_ui].y,
        32, 32, COLOR_WHITE);
    graphics_draw_text_center(font_big, text, x + w / 2.0f, y + 23.0f, 1.0f, COLOR_WHITE);
    if (text2 != NULL) graphics_draw_text_center(font_big, text2, x + w / 2.0f, y + 36.0f, 1.0f, COLOR_WHITE);
}

void game_draw_price_tag(struct DrawObject *draw, int price)
{
    char str[16];
    sprintf(str, "$%d", price);
    float w = graphics_get_text_width(font_big, str) + 10.0f;
    float x = draw->x + CARD_WIDTH / 2.0f - w / 2.0f;
    draw_ui_box(x, draw->y - 16.0f, w, 14.0f, UI_BLACK);
    graphics_draw_text_center(font_big, str, draw->x + CARD_WIDTH / 2.0f, draw->y - 9.0f, 1.0f, UI_MONEY);
}

void game_draw_tarot(struct Tarot *tarot)
{
    int tex_tarot_x, tex_tarot_y = 0;
    struct TarotType *tarot_type = &g_tarot_types[tarot->type];
    tex_tarot_x = tarot_type->u / 7;
    tex_tarot_y = tarot_type->v / 5;

    float x, y;
    game_draw_get_oscillating_position(&(tarot->draw), &x, &y);

    graphics_set_texture(tex_tarots[tex_tarot_x][tex_tarot_y], GRAPHICS_TEXTURE_FILTER_LINEAR);
    game_draw_sprite_shadow(x, y, CARD_WIDTH, CARD_HEIGHT, 1 + (tarot_type->u - tex_tarot_x * 7) * (TEXTURE_CARD_WIDTH + 2), 1 + (tarot_type->v - tex_tarot_y * 5) * (TEXTURE_CARD_HEIGHT + 2), tarot->draw.angle);
    if (tarot->edition == CARD_EDITION_NEGATIVE) game_draw_negative_begin();
    graphics_draw_rotated_quad(
        x, y, CARD_WIDTH, CARD_HEIGHT,
        1 + (tarot_type->u - tex_tarot_x * 7) * (TEXTURE_CARD_WIDTH + 2),
        1 + (tarot_type->v - tex_tarot_y * 5) * (TEXTURE_CARD_HEIGHT + 2),
        TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, COLOR_WHITE, tarot->draw.angle);
    if (tarot->edition == CARD_EDITION_NEGATIVE) game_draw_negative_end();

    if (tarot->draw.white_factor > 0.0f)
    {
        graphics_set_texture(tex_enhancers, GRAPHICS_TEXTURE_FILTER_LINEAR);
        uint32_t color = 0xFFFFFF | ((uint32_t)(255.0f * (tarot->draw.white_factor > 1.0f ? 1.0f : tarot->draw.white_factor))<<24);
        graphics_draw_quad(x, y, CARD_WIDTH, CARD_HEIGHT, g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].x, g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].y, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, color);
    }
}

void game_draw_spectral(struct Spectral *spectral)
{
    struct SpectralType *spectral_type = &g_spectral_types[spectral->type];
    int tex_x = spectral_type->u / 7;
    int tex_y = spectral_type->v / 5;
    int u = 1 + (spectral_type->u - tex_x * 7) * (TEXTURE_CARD_WIDTH + 2);
    int v = 1 + (spectral_type->v - tex_y * 5) * (TEXTURE_CARD_HEIGHT + 2);

    float x, y;
    game_draw_get_oscillating_position(&(spectral->draw), &x, &y);

    graphics_set_texture(tex_tarots[tex_x][tex_y], GRAPHICS_TEXTURE_FILTER_LINEAR);
    game_draw_sprite_shadow(x, y, CARD_WIDTH, CARD_HEIGHT, u, v, spectral->draw.angle);
    if (spectral->edition == CARD_EDITION_NEGATIVE) game_draw_negative_begin();
    graphics_draw_rotated_quad(x, y, CARD_WIDTH, CARD_HEIGHT, u, v, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, COLOR_WHITE, spectral->draw.angle);
    if (spectral->edition == CARD_EDITION_NEGATIVE) game_draw_negative_end();

    if (spectral->draw.white_factor > 0.0f)
    {
        graphics_set_texture(tex_enhancers, GRAPHICS_TEXTURE_FILTER_LINEAR);
        uint32_t color = 0xFFFFFF | ((uint32_t)(255.0f * (spectral->draw.white_factor > 1.0f ? 1.0f : spectral->draw.white_factor))<<24);
        graphics_draw_quad(x, y, CARD_WIDTH, CARD_HEIGHT, g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].x, g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].y, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, color);
    }
}

void game_draw_planet(struct Planet *planet)
{
    int tex_planet_x, tex_planet_y = 0;
    struct PlanetType *planet_type = &g_planet_types[planet->type];
    tex_planet_x = planet_type->u / 7;
    tex_planet_y = planet_type->v / 5;

    float x, y;
    game_draw_get_oscillating_position(&(planet->draw), &x, &y);

    graphics_set_texture(tex_tarots[tex_planet_x][tex_planet_y], GRAPHICS_TEXTURE_FILTER_LINEAR);
    game_draw_sprite_shadow(x, y, CARD_WIDTH, CARD_HEIGHT, 1 + (planet_type->u - tex_planet_x * 7) * (TEXTURE_CARD_WIDTH + 2), 1 + (planet_type->v - tex_planet_y * 5) * (TEXTURE_CARD_HEIGHT + 2), planet->draw.angle);
    if (planet->edition == CARD_EDITION_NEGATIVE) game_draw_negative_begin();
    graphics_draw_rotated_quad(
        x, y, CARD_WIDTH, CARD_HEIGHT,
        1 + (planet_type->u - tex_planet_x * 7) * (TEXTURE_CARD_WIDTH + 2),
        1 + (planet_type->v - tex_planet_y * 5) * (TEXTURE_CARD_HEIGHT + 2),
        TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, COLOR_WHITE, planet->draw.angle);
    if (planet->edition == CARD_EDITION_NEGATIVE) game_draw_negative_end();

    if (planet->draw.white_factor > 0.0f)
    {
        graphics_set_texture(tex_enhancers, GRAPHICS_TEXTURE_FILTER_LINEAR);
        uint32_t color = 0xFFFFFF | ((uint32_t)(255.0f * (planet->draw.white_factor > 1.0f ? 1.0f : planet->draw.white_factor))<<24);
        graphics_draw_quad(x, y, CARD_WIDTH, CARD_HEIGHT, g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].x, g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].y, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, color);
    }
}

void game_draw_booster(struct BoosterPack *booster)
{
    int tex_booster_y = 0;
    struct BoosterPackType *booster_type = &(g_booster_types[booster->type][booster->size][booster->image]);
    tex_booster_y = booster_type->v / 5;

    float x, y;
    game_draw_get_oscillating_position(&(booster->draw), &x, &y);

    graphics_set_texture(tex_boosters[tex_booster_y], GRAPHICS_TEXTURE_FILTER_LINEAR);
    game_draw_sprite_shadow(x, y, BOOSTER_WIDTH, BOOSTER_HEIGHT, 1 + (booster_type->u) * (TEXTURE_CARD_WIDTH + 2),
        1 + (booster_type->v - tex_booster_y * 5) * (TEXTURE_CARD_HEIGHT + 2), booster->draw.angle);
    graphics_draw_rotated_quad(
        x, y, BOOSTER_WIDTH, BOOSTER_HEIGHT,
        1 + (booster_type->u) * (TEXTURE_CARD_WIDTH + 2),
        1 + (booster_type->v - tex_booster_y * 5) * (TEXTURE_CARD_HEIGHT + 2),
        TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, COLOR_WHITE, booster->draw.angle);
    struct DrawObject price_draw = booster->draw;
    price_draw.x += (BOOSTER_WIDTH - CARD_WIDTH) / 2.0f;
    game_draw_price_tag(&price_draw, game_util_get_booster_price(booster));
}

void game_draw_shop_singles()
{
    for (int i = 0; i < g_game_state.shop.total_items; i++)
    {
        if (!g_game_state.shop.items[i].available) continue;

        if (g_game_state.shop.items[i].type == ITEM_TYPE_JOKER)
        {
            struct Joker *joker = &(g_game_state.shop.items[i].info.joker);
            game_draw_joker(joker);
            game_draw_price_tag(&joker->draw, game_util_get_joker_buy_price(joker));
        }
        else if (g_game_state.shop.items[i].type == ITEM_TYPE_PLANET)
        {
            struct Planet *planet = &(g_game_state.shop.items[i].info.planet);
            game_draw_planet(planet);
            game_draw_price_tag(&planet->draw, game_util_get_planet_buy_price(planet));
        }
        else if (g_game_state.shop.items[i].type == ITEM_TYPE_TAROT)
        {
            struct Tarot *tarot = &(g_game_state.shop.items[i].info.tarot);
            game_draw_tarot(tarot);
            game_draw_price_tag(&tarot->draw, game_util_get_tarot_buy_price(tarot));
        }
    }
}
void game_draw_shop_boosters()
{
    for (int i = 0; i < g_game_state.shop.total_boosters; i++)
    {
        if (!g_game_state.shop.boosters[i].available) continue;

        struct BoosterPack *booster = &(g_game_state.shop.boosters[i].booster);
        game_draw_booster(booster);
    }
}

#define DRAW_SHOP_VOUCHER_X  110.0f
#define DRAW_SHOP_VOUCHER_W  108.0f
#define DRAW_SHOP_VOUCHER_Y  184.0f

// The voucher logic never places its draw objects: the slot position is derived here from the
// slot index (shop.vouchers[i].draw keeps only its oscillation phase).
static struct DrawObject game_get_shop_voucher_draw(int slot)
{
    struct DrawObject draw = g_game_state.shop.vouchers[slot].draw;
    draw.x = game_util_get_item_position(slot, g_game_state.shop.total_vouchers, DRAW_SHOP_VOUCHER_X, DRAW_SHOP_VOUCHER_W, CARD_WIDTH);
    draw.y = DRAW_SHOP_VOUCHER_Y;
    return draw;
}

static void game_draw_voucher(int type, struct DrawObject *draw)
{
    float x, y;
    int u, v;
    game_draw_get_oscillating_position(draw, &x, &y);
    game_bind_voucher(type, &u, &v);
    game_draw_sprite_shadow(x, y, CARD_WIDTH, CARD_HEIGHT, u, v, draw->angle);
    graphics_draw_rotated_quad(x, y, CARD_WIDTH, CARD_HEIGHT, u, v, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, COLOR_WHITE, draw->angle);
}

static void game_draw_voucher_hint(int type, struct DrawObject *draw)
{
    const struct VoucherDef *def = &g_voucher_defs[type];
    const char *lines[HINT_VOUCHER_LENGTH];
    int line_count = 0;
    for (int i = 0; i < HINT_VOUCHER_LENGTH && def->hint_lines[i] != NULL; i++) lines[line_count++] = def->hint_lines[i];

    float height = game_hint_height(line_count, -1, -1);
    game_draw_hint(draw, draw->y - height - 18.0f, def->name, lines, line_count, NULL, -1, -1);
}

// Shop voucher area left of the boosters (G.shop_vouchers in a black box with "ANTE n VOUCHER").
static void game_draw_shop_vouchers(float area_x, float area_y)
{
    char str[24];
    draw_ui_rect(area_x, area_y, 112.0f, 84.0f, 4.0f, UI_BLACK);
    sprintf(str, "ANTE %d VOUCHER", g_game_state.ante);
    graphics_draw_text_center(font_small, str, area_x + 56.0f, area_y + 78.0f, 1.0f, UI_JOKER_GREY);

    for (int i = 0; i < g_game_state.shop.total_vouchers; i++)
    {
        if (!g_game_state.shop.vouchers[i].available) continue;
        if (g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_VOUCHERS && i == g_game_state.highlighted_item) continue;
        struct DrawObject draw = game_get_shop_voucher_draw(i);
        game_draw_voucher(g_game_state.shop.vouchers[i].type, &draw);
        game_draw_price_tag(&draw, game_util_get_voucher_buy_price());
    }
}

static void game_draw_shop_selected_voucher()
{
    if (g_game_state.input_focused_zone != INPUT_FOCUSED_ZONE_SHOP_VOUCHERS) return;
    int slot = g_game_state.highlighted_item;
    if (slot < 0 || slot >= g_game_state.shop.total_vouchers || !g_game_state.shop.vouchers[slot].available) return;

    struct DrawObject draw = game_get_shop_voucher_draw(slot);
    int type = g_game_state.shop.vouchers[slot].type;
    game_draw_card_frame(&draw);
    game_draw_voucher(type, &draw);
    game_draw_price_tag(&draw, game_util_get_voucher_buy_price());
    game_draw_item_button(&draw, GAMEPAD_UI_RIGHT_TRIGGER, "Redeem", NULL, COLOR_RED_BUTTON, false);
    game_draw_voucher_hint(type, &draw);
}

void game_draw_shop_selected_single()
{
    if (g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_SINGLES)
    {
        struct DrawObject *draw = NULL;
        int type = g_game_state.shop.items[g_game_state.highlighted_item].type;
        switch (type)
        {
            case ITEM_TYPE_JOKER:  draw = &g_game_state.shop.items[g_game_state.highlighted_item].info.joker.draw;  break;
            case ITEM_TYPE_CARD:   draw = &g_game_state.shop.items[g_game_state.highlighted_item].info.card.draw;   break;
            case ITEM_TYPE_PLANET: draw = &g_game_state.shop.items[g_game_state.highlighted_item].info.planet.draw; break;
            case ITEM_TYPE_TAROT:  draw = &g_game_state.shop.items[g_game_state.highlighted_item].info.tarot.draw;  break;
            default: break;
        }

        if (draw != NULL)
        {
            game_draw_card_frame(draw);
            game_draw_item_button(draw, GAMEPAD_UI_RIGHT_TRIGGER, "Buy", NULL, COLOR_RED_BUTTON, false);
            if (type == ITEM_TYPE_PLANET || type == ITEM_TYPE_TAROT)
            {
                game_draw_item_button(draw, GAMEPAD_UI_LEFT_TRIGGER, "Buy", "&Use", COLOR_GREEN_BUTTON, true);
            }
        }

        switch (type)
        {
            case ITEM_TYPE_JOKER:  game_draw_joker_hint(&(g_game_state.shop.items[g_game_state.highlighted_item].info.joker));   break;
            case ITEM_TYPE_CARD:   game_draw_card_hint(&(g_game_state.shop.items[g_game_state.highlighted_item].info.card));     break;
            case ITEM_TYPE_PLANET: game_draw_planet_hint(&(g_game_state.shop.items[g_game_state.highlighted_item].info.planet)); break;
            case ITEM_TYPE_TAROT:  game_draw_tarot_hint(&(g_game_state.shop.items[g_game_state.highlighted_item].info.tarot));   break;
            default: break;
        }
    }
}

void game_draw_shop_selected_booster()
{
    if (g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_BOOSTERS)
    {
        struct DrawObject *draw = &(g_game_state.shop.boosters[g_game_state.highlighted_item].booster.draw);
        struct DrawObject btn_draw = *draw;
        btn_draw.x += (BOOSTER_WIDTH - CARD_WIDTH);

        game_draw_booster_frame(draw);
        game_draw_item_button(&btn_draw, GAMEPAD_UI_RIGHT_TRIGGER, "Open", NULL, COLOR_GREEN_BUTTON, false);
        game_draw_booster_hint(&(g_game_state.shop.boosters[g_game_state.highlighted_item].booster));
    }
}

void game_draw_consumables()
{
    draw_ui_rect(DRAW_CONSUMABLES_X - 2.0f, DRAW_CONSUMABLES_y - 2.0f, DRAW_CONSUMABLES_WIDTH + 4.0f, CARD_HEIGHT + 4.0f, 4.0f, AREA_COLOR);

    for (int i = 0; i < g_game_state.consumables.item_count; i++)
    {
        if (i == g_game_state.highlighted_item && g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_CONSUMABLES) continue;
        if (g_game_state.consumables.items[i].type == ITEM_TYPE_PLANET) game_draw_planet(&(g_game_state.consumables.items[i].planet));
        if (g_game_state.consumables.items[i].type == ITEM_TYPE_TAROT) game_draw_tarot(&(g_game_state.consumables.items[i].tarot));
        if (g_game_state.consumables.items[i].type == ITEM_TYPE_SPECTRAL) game_draw_spectral(&(g_game_state.consumables.items[i].spectral));
    }

    char str[24];
    sprintf(str, "%d/%d", g_game_state.consumables.item_count, g_game_state.consumable_slots);
    graphics_draw_text(font_small, str, DRAW_CONSUMABLES_X + DRAW_CONSUMABLES_WIDTH - graphics_get_text_width(font_small, str), DRAW_CONSUMABLES_y + CARD_HEIGHT + 2.0f, 1.0f, COLOR_WHITE);

    if (g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_CONSUMABLES)
    {
        if (g_game_state.consumables.items[g_game_state.highlighted_item].type == ITEM_TYPE_PLANET)
        {
            struct Planet *selected_planet = &(g_game_state.consumables.items[g_game_state.highlighted_item].planet);
            game_draw_card_frame(&selected_planet->draw);
            game_draw_planet(selected_planet);
            sprintf(str, "$%d", game_util_get_planet_sell_price(selected_planet));
            game_draw_item_button(&selected_planet->draw, GAMEPAD_UI_LEFT_TRIGGER, "Sell", str, UI_GREEN, true);
            game_draw_item_button(&selected_planet->draw, GAMEPAD_UI_RIGHT_TRIGGER, "Use", NULL, UI_RED, false);
            game_draw_planet_hint(selected_planet);
        }
        else if (g_game_state.consumables.items[g_game_state.highlighted_item].type == ITEM_TYPE_TAROT)
        {
            struct Tarot *selected_tarot = &(g_game_state.consumables.items[g_game_state.highlighted_item].tarot);
            game_draw_card_frame(&selected_tarot->draw);
            game_draw_tarot(selected_tarot);
            sprintf(str, "$%d", game_util_get_tarot_sell_price(selected_tarot));
            game_draw_item_button(&selected_tarot->draw, GAMEPAD_UI_LEFT_TRIGGER, "Sell", str, UI_GREEN, true);
            game_draw_item_button(&selected_tarot->draw, GAMEPAD_UI_RIGHT_TRIGGER, "Use", NULL, UI_RED, false);
            game_draw_tarot_hint(selected_tarot);
        }
        else if (g_game_state.consumables.items[g_game_state.highlighted_item].type == ITEM_TYPE_SPECTRAL)
        {
            struct Spectral *selected_spectral = &(g_game_state.consumables.items[g_game_state.highlighted_item].spectral);
            game_draw_card_frame(&selected_spectral->draw);
            game_draw_spectral(selected_spectral);
            sprintf(str, "$%d", game_util_get_spectral_sell_price(selected_spectral));
            game_draw_item_button(&selected_spectral->draw, GAMEPAD_UI_LEFT_TRIGGER, "Sell", str, UI_GREEN, true);
            game_draw_item_button(&selected_spectral->draw, GAMEPAD_UI_RIGHT_TRIGGER, "Use", NULL, UI_RED, false);
            game_draw_spectral_hint(selected_spectral);
        }
    }
}

void game_draw_top_jokers()
{
    draw_ui_rect(DRAW_JOKERS_X - 2.0f, DRAW_JOKERS_Y - 2.0f, DRAW_JOKERS_WIDTH + 4.0f, CARD_HEIGHT + 4.0f, 4.0f, AREA_COLOR);

    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
    {
        if (i == g_game_state.highlighted_item && g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_JOKERS) continue;
        game_draw_joker(&g_game_state.jokers.jokers[i]);
    }

    char str[24];
    sprintf(str, "%d/%d", g_game_state.jokers.joker_count, g_game_state.joker_slots + g_game_state.jokers.negative_count);
    graphics_draw_text(font_small, str, DRAW_JOKERS_X, DRAW_JOKERS_Y + CARD_HEIGHT + 2.0f, 1.0f, COLOR_WHITE);

    if (g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_JOKERS)
    {
        struct Joker *selected_joker = &g_game_state.jokers.jokers[g_game_state.highlighted_item];
        game_draw_card_frame(&selected_joker->draw);
        game_draw_joker(selected_joker);
        if (selected_joker->face_down) strcpy(str, "$?");
        else sprintf(str, "$%d", game_util_get_joker_sell_price(selected_joker));
        game_draw_item_button(&selected_joker->draw, GAMEPAD_UI_LEFT_TRIGGER, "Sell", str, UI_GREEN, true);
        game_draw_joker_hint(&(g_game_state.jokers.jokers[g_game_state.highlighted_item]));
    }
}

void game_draw_ingame_hand()
{
    draw_ui_rect(DRAW_HAND_X + CARD_WIDTH / 2, game_get_hand_y() - 2.0f, DRAW_HAND_WIDTH - CARD_WIDTH, CARD_HEIGHT + 4.0f, 4.0f, AREA_COLOR);

    for (int i = 0; i < g_game_state.hand.card_count; i++)
    {
        game_draw_card(g_game_state.hand.cards[i], NULL);
    }

    if (g_game_state.show_highlighted_card && g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_HAND)
    {
        if (g_game_state.highlighted_item > -1 && g_game_state.highlighted_item < g_game_state.hand.card_count)
        {
            game_draw_card_hint(g_game_state.hand.cards[g_game_state.highlighted_item]);
        }
    }

    for (int i = 0; i < g_game_state.played_hand.card_count; i++)
    {
        game_draw_card(g_game_state.played_hand.cards[i], NULL);
    }

    char str[24];
    sprintf(str, "%d/%d", g_game_state.hand.card_count, game_util_get_hand_size());
    graphics_draw_text(font_small, str, DRAW_HAND_X + CARD_WIDTH / 2.0f, MIN(game_get_hand_y() + CARD_HEIGHT + 6.0f, SCREEN_HEIGHT - 12.0f), 1.0f, COLOR_WHITE);

    if (game_get_hand_y() == DRAW_HAND_Y)
    {
        float center = DRAW_HAND_X + (DRAW_HAND_WIDTH / 2.0f);
        float y = DRAW_HAND_Y + CARD_HEIGHT + 4.0f;

        // Play Hand (blue) | Sort Hand box with Rank/Suit (orange) | Discard (red), like the real hand buttons
        float x = center - 126.0f;
        draw_ui_button(x, y, 82.0f, 24.0f, UI_BLUE, g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_HAND_PLAY);
        graphics_draw_text_center(font_big, "Play Hand", x + 50.0f, y + 12.0f, 1.0f, COLOR_WHITE);
        graphics_set_texture(tex_gamepad_ui, GRAPHICS_TEXTURE_FILTER_LINEAR);
        graphics_draw_quad(x + 2.0f, y + 4.0f, 16.0f, 16.0f,
            g_gamepad_ui_text_coords[GAMEPAD_UI_SQUARE].x, g_gamepad_ui_text_coords[GAMEPAD_UI_SQUARE].y, 32, 32, COLOR_WHITE);

        x = center - 41.0f;
        draw_ui_box(x, y - 2.0f, 82.0f, 31.0f, UI_BLACK);
        graphics_draw_text_center(font_small, "Sort Hand", center, y + 4.5f, 1.0f, COLOR_WHITE);
        draw_ui_button(x + 3.0f, y + 12.0f, 36.0f, 14.0f, UI_ORANGE, g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_SORT_HAND_RANK);
        graphics_draw_text_center(font_big, "Rank", x + 21.0f, y + 19.0f, 1.0f, COLOR_WHITE);
        draw_ui_button(x + 43.0f, y + 12.0f, 36.0f, 14.0f, UI_ORANGE, g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_SORT_HAND_SUIT);
        graphics_draw_text_center(font_big, "Suit", x + 61.0f, y + 19.0f, 1.0f, COLOR_WHITE);

        x = center + 44.0f;
        draw_ui_button(x, y, 80.0f, 24.0f, UI_RED, g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_HAND_DISCARD);
        graphics_draw_text_center(font_big, "Discard", x + 31.0f, y + 12.0f, 1.0f, COLOR_WHITE);
        graphics_set_texture(tex_gamepad_ui, GRAPHICS_TEXTURE_FILTER_LINEAR);
        graphics_draw_quad(x + 61.0f, y + 4.0f, 16.0f, 16.0f,
            g_gamepad_ui_text_coords[GAMEPAD_UI_TRIANGLE].x, g_gamepad_ui_text_coords[GAMEPAD_UI_TRIANGLE].y, 32, 32, COLOR_WHITE);
    }
}

void game_draw_booster_hand()
{
    draw_ui_rect(DRAW_HAND_X - 2.0f, DRAW_HAND_Y_IN_BOOSTER - 2.0f, DRAW_HAND_WIDTH + 4.0f, CARD_HEIGHT + 4.0f, 4.0f, AREA_COLOR);

    for (int i = 0; i < g_game_state.hand.card_count; i++)
    {
        game_draw_card(g_game_state.hand.cards[i], NULL);
    }
}

void game_draw_booster_hand_selected_card()
{
    if (g_game_state.show_highlighted_card && g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_HAND)
    {
        if (g_game_state.highlighted_item > -1 && g_game_state.highlighted_item < g_game_state.hand.card_count)
        {
            game_draw_card_hint(g_game_state.hand.cards[g_game_state.highlighted_item]);
        }
    }
}

void game_draw_deck()
{
    char str[24];

    if (g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_DECK)
    {
        struct DrawObject draw;
        draw.x = DRAW_DECK_X;
        draw.y = DRAW_DECK_Y;
        game_draw_card_frame(&(draw));
    }

    // A short stack of backs gives the deck its thickness
    int u, v;
    game_bind_deck_back(&u, &v);
    game_draw_sprite_shadow(DRAW_DECK_X, DRAW_DECK_Y, CARD_WIDTH, CARD_HEIGHT, u, v, 0.0f);
    for (int i = 2; i >= 0; i--)
    {
        graphics_draw_quad(DRAW_DECK_X - i, DRAW_DECK_Y - i, CARD_WIDTH, CARD_HEIGHT, u, v, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, i == 0 ? COLOR_WHITE : 0xFFA0A0A0);
    }
    sprintf(str, "%d/%d", g_game_state.current_deck.card_count, g_game_state.full_deck.card_count);
    graphics_draw_text_center(font_small, str, DRAW_DECK_X + (CARD_WIDTH / 2.0f), DRAW_DECK_Y + CARD_HEIGHT + 9.0f, 1.0f, COLOR_WHITE);
}

// Blind:set_text: both description lines joined, The Ox's #1# replaced by its poker hand.
static void game_get_blind_description(const struct BlindType *blind, char *out, size_t size)
{
    const char *first = blind->description[0] ? blind->description[0] : "";
    const char *second = blind->description[1] ? blind->description[1] : "";
    const char *sep = (first[0] && second[0]) ? " " : "";
    const char *var = strstr(first, "#1#");
    if (var != NULL)
    {
        snprintf(out, size, "%.*s%s%s%s%s", (int)(var - first), first,
            g_poker_hand_names[g_game_state.blind_state.ox_most_played_hand], var + 3, sep, second);
    }
    else
    {
        snprintf(out, size, "%s%s%s", first, sep, second);
    }
}

// A tag's hint lines as one plain string for the word wrap: colour codes (#x) dropped, Orbital
// Tag naming its pre-rolled poker hand like tag.lua's loc_vars.
static void game_get_tag_description(const struct ActiveTag *tag, char *out, size_t size)
{
    const struct TagDef *def = &g_tag_defs[tag->type];
    size_t n = 0;
    for (int i = 0; i < HINT_TAG_LENGTH && def->hint_lines[i] != NULL; i++)
    {
        for (const char *p = def->hint_lines[i]; *p && n + 2 < size; p++)
        {
            if (*p == '#' && p[1]) { p++; continue; }
            out[n++] = *p;
        }
        if (n + 2 < size) out[n++] = ' ';
    }
    out[n > 0 ? n - 1 : 0] = '\0';
    if (tag->type == TAG_ORBITAL && n < size)
    {
        snprintf(out + strlen(out), size - strlen(out), " (%s)", g_poker_hand_names[tag->orbital_hand]);
    }
}

// Greedy word wrap of `text` into centred lines no wider than max_w (the text is restored
// afterwards). Returns the line count; draw = false only measures.
static int game_draw_wrapped_text_center(char *text, float cx, float y, float max_w, float line_h, uint32_t color, bool draw)
{
    int lines = 1;
    char *start = text, *brk = NULL;
    for (char *p = text; ; p++)
    {
        if (*p != ' ' && *p != '\0') continue;
        char c = *p;
        *p = '\0';
        bool fits = graphics_get_text_width(font_small, start) <= max_w;
        *p = c;
        if (!fits && brk != NULL)
        {
            *brk = '\0';
            if (draw) graphics_draw_text_center(font_small, start, cx, y, 1.0f, color);
            *brk = ' ';
            y += line_h;
            lines++;
            start = brk + 1;
        }
        if (c == '\0') break;
        brk = p;
    }
    if (draw) graphics_draw_text_center(font_small, start, cx, y, 1.0f, color);
    return lines;
}

#define DRAW_TAGS_X         458.0f
#define DRAW_TAGS_Y         92.0f
#define DRAW_TAGS_HEIGHT    94.0f
#define DRAW_TAG_SIZE       18.0f

// The boss effect stays on screen while the hand is picked (the real HUD's blind description).
// Blind:disable blanks the text; here it is greyed and struck through so the player sees why.
static void game_draw_boss_banner()
{
    struct BlindType *blind = &g_game_state.current_blinds[g_game_state.blind];
    if (!blind->boss) return;

    static int cached_blind = -1;
    static int cached_ox_hand = -1;
    static char text[96];
    static float tw = 0.0f;
    if (cached_blind != blind->type || cached_ox_hand != g_game_state.blind_state.ox_most_played_hand)
    {
        game_get_blind_description(blind, text, sizeof(text));
        tw = graphics_get_text_width(font_small, text);
        cached_blind = blind->type;
        cached_ox_hand = g_game_state.blind_state.ox_most_played_hand;
    }
    bool disabled = g_game_state.blind_state.disabled;
    uint32_t text_col = disabled ? UI_JOKER_GREY : COLOR_WHITE;
    float box_w = tw + 12.0f;
    float right_limit = DRAW_TAGS_X;
    float box_x = CLAMP(DRAW_HAND_X + DRAW_HAND_WIDTH / 2.0f - box_w / 2.0f, DRAW_LEFT_INFO_WIDTH + 4.0f, right_limit - box_w - 4.0f);
    float cx = box_x + box_w / 2.0f;
    const float y = 90.0f;

    draw_ui_box(box_x, y, box_w, 16.0f, UI_BLACK);
    graphics_draw_text_center(font_small, text, cx, y + 8.0f, 1.0f, text_col);
    if (disabled) graphics_draw_solid_quad(cx - tw / 2.0f - 2.0f, y + 8.0f, tw + 4.0f, 1.0f, text_col);
}

// Blind:change_colour (blind.lua): DYN_UI.MAIN/DARK follow the blind; BOSS_MAIN/BOSS_DARK
// (the HUD boxes) are only tinted by boss blinds. The shop trims the HUD red.
static void game_draw_hud_colours(uint32_t *main_col, uint32_t *dark_col, uint32_t *box_col, uint32_t *box_dark_col)
{
    struct BlindType *blind = &g_game_state.current_blinds[g_game_state.blind];
    bool shop = g_game_state.stage == GAME_STAGE_SHOP;
    uint32_t col = shop ? ui_mix(UI_RED, UI_BLACK, 0.9f) : blind->color;
    *main_col = col;
    *dark_col = ui_mix(col, UI_BLACK, 0.4f);
    if (blind->boss && !shop)
    {
        *box_col = col;
        *box_dark_col = ui_mix(col, UI_BLACK, 0.2f);
    }
    else
    {
        *box_col = ui_darken(UI_BLACK, 0.05f);
        *box_dark_col = ui_lighten(UI_BLACK, 0.07f);
    }
}

#define HUD_ROW_HEIGHT      15.0f
#define HUD_VALUE_WIDTH     28.0f

// HUD counter row (Hands, Discards, Ante, Round): label on the left, value in a darker inset
// on the right. The real HUD pairs them side by side; at 1x "Discards" alone fills half the
// panel, so they stack.
static void game_draw_hud_counter(float x, float y, float w, const char *label, const char *value, uint32_t value_color, uint32_t box_col, uint32_t box_dark_col)
{
    draw_ui_box(x, y, w, HUD_ROW_HEIGHT, box_col);
    graphics_draw_text(font_small, label, x + 4.0f, y + 2.0f, 1.0f, COLOR_WHITE);
    draw_ui_rect(x + w - HUD_VALUE_WIDTH - 2.0f, y + 1.0f, HUD_VALUE_WIDTH, HUD_ROW_HEIGHT - 2.0f, 3.0f, box_dark_col);
    graphics_draw_text_center(font_big, value, x + w - 2.0f - HUD_VALUE_WIDTH / 2.0f, y + HUD_ROW_HEIGHT / 2.0f, 1.0f, value_color);
}

static void game_draw_blind_chip(struct BlindType *blind_type, float x, float y, float size)
{
    int tex_x = blind_type->u / 15;
    int tex_y = blind_type->v / 15;
    graphics_set_texture(tex_blind_chips[tex_x][tex_y], GRAPHICS_TEXTURE_FILTER_LINEAR);
    graphics_draw_quad(x, y, size, size,
        1 + (blind_type->u - tex_x * 15) * (BLIND_CHIP_WIDTH + 2),
        1 + (blind_type->v - tex_y * 15) * (BLIND_CHIP_HEIGHT + 2),
        BLIND_CHIP_WIDTH, BLIND_CHIP_HEIGHT, COLOR_WHITE);
}

// G.HUD_tags: every owned tag is its own sprite (a Double Tag gained twice shows as two), stacked
// in a column on the free strip right of the play area, newest at the bottom. The stack keeps a
// 1px gap up to 5 tags, then overlaps evenly so it never leaves the strip (32 tags max).
static void game_draw_active_tags()
{
    int count = g_game_state.active_tag_count;
    if (count <= 0) return;
    float step = count > 1 ? MIN(DRAW_TAG_SIZE + 1.0f, (DRAW_TAGS_HEIGHT - DRAW_TAG_SIZE) / (count - 1)) : 0.0f;
    for (int i = 0; i < count; i++)
    {
        game_draw_tag_icon(g_game_state.active_tags[i].type, DRAW_TAGS_X, DRAW_TAGS_Y + step * i, DRAW_TAG_SIZE, COLOR_WHITE);
    }
}

// Compact HUD label for poker hands wider than the 92px left panel.
static const char *game_hud_poker_hand_name(int hand)
{
    if (hand == GAME_POKER_HAND_THREE_OF_A_KIND) return "3 of a Kind";
    if (hand == GAME_POKER_HAND_FOUR_OF_A_KIND) return "4 of a Kind";
    return g_poker_hand_names[hand];
}

void game_draw_left_info()
{
    static int shop_anim = 0;
    char str[24];
    uint32_t main_col, dark_col, box_col, box_dark_col;
    game_draw_hud_colours(&main_col, &dark_col, &box_col, &box_dark_col);

    const float left = 4.0f;
    const float width = DRAW_LEFT_INFO_WIDTH - 6.0f;
    const float center = left + width / 2.0f;

    draw_ui_rect(1.0f, 2.0f, DRAW_LEFT_INFO_WIDTH, SCREEN_HEIGHT - 4.0f, 5.0f, main_col);
    draw_ui_rect(3.0f, 4.0f, DRAW_LEFT_INFO_WIDTH - 4.0f, SCREEN_HEIGHT - 8.0f, 4.0f, box_dark_col);

    float y = 5.0f;

    switch (g_game_state.stage)
    {
        case GAME_STAGE_BLINDS:
        {
            bool reroll_owned = voucher_is_owned(&g_game_state, VOUCHER_DIRECTORS_CUT) || voucher_is_owned(&g_game_state, VOUCHER_RETCON);
            float text_y = reroll_owned ? y + 7.0f : y + 18.0f;
            graphics_draw_text_center(font_big, "Choose your", center, text_y, 1.0f, COLOR_WHITE);
            graphics_draw_text_center(font_big, "next Blind", center, text_y + 14.0f, 1.0f, COLOR_WHITE);
            if (reroll_owned)
            {
                // create_UIBox_blind_select: "Reroll Boss / $10" under the prompt, greyed when unaffordable or used
                bool enabled = voucher_can_reroll_boss(&g_game_state, game_util_has_joker_type(JOKER_TYPE_CREDIT_CARD));
                float by = y + 31.0f;
                draw_ui_button(left + 2.0f, by, width - 4.0f, 27.0f, enabled ? UI_RED : UI_GREY, false);
                graphics_draw_text_center(font_small, "Reroll Boss", center, by + 7.0f, 1.0f, COLOR_WHITE);
                sprintf(str, "$%d", VOUCHER_BOSS_REROLL_COST);
                static float cost_w = -1.0f;
                if (cost_w < 0.0f) cost_w = graphics_get_text_width(font_small, str);
                float group_x = center - (14.0f + cost_w) / 2.0f;
                graphics_set_texture(tex_gamepad_ui, GRAPHICS_TEXTURE_FILTER_LINEAR);
                graphics_draw_quad(group_x, by + 13.0f, 12.0f, 12.0f,
                    g_gamepad_ui_text_coords[GAMEPAD_UI_SQUARE].x, g_gamepad_ui_text_coords[GAMEPAD_UI_SQUARE].y, 32, 32, COLOR_WHITE);
                graphics_draw_text_center(font_small, str, group_x + 14.0f + cost_w / 2.0f, by + 19.5f, 1.0f, COLOR_WHITE);
            }
            break;
        }
        case GAME_STAGE_INGAME:
        {
            struct BlindType *blind_type = &g_game_state.current_blinds[g_game_state.blind];
            draw_ui_box(left, y, width, 14.0f, main_col);
            graphics_draw_text_center(font_big, game_util_get_blind_name(g_game_state.blind), center, y + 7.0f, 1.0f, COLOR_WHITE);

            draw_ui_rect(left, y + 16.0f, width, 42.0f, 3.0f, dark_col);
            graphics_draw_text_center(font_small, "Target score", center, y + 23.0f, 1.0f, COLOR_WHITE);
            game_draw_blind_chip(blind_type, left + 3.0f, y + 33.0f, 22.0f);
            float score_cx = left + 27.0f + (width - 29.0f) / 2.0f;
            format_score(game_get_current_blind_score(), str, sizeof(str));
            game_draw_number(str, score_cx, y + 44.5f, width - 29.0f, UI_RED);
            break;
        }
        case GAME_STAGE_SHOP:
        {
            if (g_game_counter % 6 == 0) shop_anim++;
            if (shop_anim > 3) shop_anim = 0;

            graphics_set_texture(tex_shop, GRAPHICS_TEXTURE_FILTER_LINEAR);
            graphics_draw_quad(left, y + 3.0f, width, 50.0f, 113 * shop_anim, 0, 113, 57, COLOR_WHITE);
            break;
        }
    }

    // Round score: "Round" / "score" stacked, the value in the inset
    y = 65.0f;
    draw_ui_box(left, y, width, 29.0f, box_col);
    graphics_draw_text_center(font_small, "Round", left + 20.5f, y + 7.5f, 1.0f, COLOR_WHITE);
    graphics_draw_text_center(font_small, "score", left + 20.5f, y + 21.0f, 1.0f, COLOR_WHITE);
    draw_ui_rect(left + 41.0f, y + 2.0f, width - 43.0f, 25.0f, 3.0f, box_dark_col);
    format_score(g_game_state.score, str, sizeof(str));
    game_draw_number(str, left + 41.0f + (width - 43.0f) / 2.0f, y + 14.5f, width - 47.0f, COLOR_WHITE);

    // Poker hand: name and level, chips X mult
    y = 97.0f;
    draw_ui_box(left, y, width, 50.0f, ui_darken(UI_BLACK, 0.1f));
    if (g_game_state.current_poker_hand != GAME_POKER_HAND_NONE)
    {
        // "Flush lvl.1" on one line like the real HUD; long names put the level underneath
        int hand = g_game_state.current_poker_hand;
        int lvl = g_game_state.poker_hand_level[hand];
        const char *name = game_hud_poker_hand_name(hand);
        sprintf(str, "lvl.%d", lvl);
        static int cached_hand = -1, cached_lvl = -1;
        static float cached_name_w = 0.0f, cached_lvl_w = 0.0f;
        if (cached_hand != hand || cached_lvl != lvl)
        {
            cached_name_w = graphics_get_text_width(font_big, name);
            cached_lvl_w = graphics_get_text_width(font_small, str);
            cached_hand = hand;
            cached_lvl = lvl;
        }
        if (cached_name_w + 4.0f + cached_lvl_w <= width - 2.0f)
        {
            float x0 = center - (cached_name_w + 4.0f + cached_lvl_w) / 2.0f;
            graphics_draw_text(font_big, name, x0, y + 7.0f, 1.0f, COLOR_WHITE);
            graphics_draw_text(font_small, str, x0 + cached_name_w + 4.0f, y + 7.0f, 1.0f, UI_JOKER_GREY);
        }
        else
        {
            graphics_draw_text_center(font_big, name, center, y + 6.5f, 1.0f, COLOR_WHITE);
            graphics_draw_text_center(font_small, str, center, y + 18.5f, 1.0f, UI_JOKER_GREY);
        }
    }

    float jiggle_x = 0.0f, jiggle_y = 0.0f;
    if (g_game_state.stage == GAME_STAGE_INGAME && g_game_state.sub_stage == GAME_SUBSTAGE_INGAME_PICK_HAND &&
        g_game_state.current_base_chips * g_game_state.current_base_mult >= game_get_current_blind_score())
    {
        jiggle_x = rand() % 3 - 1;
        jiggle_y = rand() % 3 - 1;
    }
    float box_w = (width - 12.0f) / 2.0f;
    draw_ui_box(left + 2.0f + jiggle_x, y + 25.0f + jiggle_y, box_w, 23.0f, UI_BLUE);
    draw_ui_box(left + width - 2.0f - box_w - jiggle_x, y + 25.0f - jiggle_y, box_w, 23.0f, UI_RED);
    graphics_draw_text_center(font_big, "X", center, y + 36.5f, 1.0f, UI_RED);
    format_score(g_game_state.current_base_chips, str, sizeof(str));
    game_draw_number(str, left + 2.0f + box_w / 2.0f + jiggle_x, y + 36.5f + jiggle_y, box_w - 4.0f, COLOR_WHITE);
    format_score(g_game_state.current_base_mult, str, sizeof(str));
    game_draw_number(str, left + width - 2.0f - box_w / 2.0f - jiggle_x, y + 36.5f - jiggle_y, box_w - 4.0f, COLOR_WHITE);

    y = 150.0f;
    sprintf(str, "%d", g_game_state.current_hands);
    game_draw_hud_counter(left, y, width, "Hands", str, UI_BLUE, box_col, box_dark_col);
    sprintf(str, "%d", g_game_state.current_discards);
    game_draw_hud_counter(left, y + 17.0f, width, "Discards", str, UI_RED, box_col, box_dark_col);

    // Money
    y = 185.0f;
    draw_ui_box(left, y, width, 25.0f, box_col);
    draw_ui_rect(left + 3.0f, y + 1.0f, width - 6.0f, 23.0f, 3.0f, box_dark_col);
    sprintf(str, "$%d", g_game_state.wealth);
    game_draw_number(str, center, y + 12.5f, width - 10.0f, UI_MONEY);

    // Ante (with the stake chip after the label), Round
    y = 213.0f;
    if (g_game_state.endless) sprintf(str, "%d", g_game_state.ante);
    else sprintf(str, "%d/8", g_game_state.ante);
    game_draw_hud_counter(left, y, width, "Ante", str, UI_FILTER, box_col, box_dark_col);
    static float ante_w = -1.0f;
    if (ante_w < 0.0f) ante_w = graphics_get_text_width(font_small, "Ante");
    game_draw_stake_chip(g_game_state.selected_stake, left + 4.0f + ante_w + 4.0f, y + 2.0f, 11.0f);
    sprintf(str, "%d", g_game_state.round);
    game_draw_hud_counter(left, y + 17.0f, width, "Round", str, UI_FILTER, box_col, box_dark_col);

    // Run Info
    y = 249.0f;
    draw_ui_button(left, y, width, 15.0f, UI_RED, g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_RUN_INFO);
    graphics_draw_text_center(font_big, "Run Info", center, y + 7.5f, 1.0f, COLOR_WHITE);

    game_draw_active_tags();
}

void game_draw_cash_out_panel()
{
    char str[48];

    const float x = 110.0f, w = 300.0f;
    float y = g_game_state.cash_out_panel_y;

    game_draw_panel(x, y, w, SCREEN_HEIGHT - 96.0f);
    y += 6.0f;
    if (g_game_state.cash_out_done)
    {
        sprintf(str, "Cash Out: $%d", g_game_state.cash_out_value);
        draw_ui_button(x + 20.0f, y, w - 40.0f, 22.0f, UI_ORANGE, g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_CASH_OUT_PANEL);
        graphics_draw_text_center(font_big, str, x + w / 2.0f, y + 11.0f, 1.0f, COLOR_WHITE);
    }
    y += 30.0f;
    if (g_game_state.cash_out_blind > 0)
    {
        struct BlindType *blind_type = &g_game_state.current_blinds[g_game_state.blind];
        draw_ui_rect(x + 6.0f, y, w - 12.0f, 42.0f, 3.0f, UI_BLACK);
        game_draw_blind_chip(blind_type, x + 10.0f, y + 5.0f, BLIND_CHIP_WIDTH);
        graphics_draw_text(font_small, "Score at least", x + 14.0f + BLIND_CHIP_WIDTH, y + 3.0f, 1.0f, COLOR_WHITE);
        format_score(game_get_current_blind_score(), str, sizeof(str));
        int score_font = graphics_get_text_width(font_huge, str) <= 130.0f ? font_huge : font_big;
        graphics_draw_text(score_font, str, x + 14.0f + BLIND_CHIP_WIDTH, y + 17.0f, 1.0f, UI_RED);
        game_draw_cash_out_money(x + w - 12.0f, y + 15.0f, g_game_state.cash_out_blind);
        y += 48.0f;
    }
    // add_round_eval_row order: hands, discards, jokers, tags, interest.
    // cash_out_hands / cash_out_discards hold dollars; the count shown is dollars / rate.
    if (g_game_state.cash_out_hands > 0)
    {
        int rate = deck_money_per_hand(&g_game_state);
        sprintf(str, "%d", g_game_state.cash_out_hands / rate);
        graphics_draw_text(font_big, str, x + 10.0f, y, 1.0f, UI_BLUE);
        sprintf(str, "Remaining Hands ($%d each)", rate);
        graphics_draw_text(font_small, str, x + 30.0f, y, 1.0f, COLOR_WHITE);
        game_draw_cash_out_money(x + w - 12.0f, y, g_game_state.cash_out_hands);
        y += 16.0f;
    }
    if (g_game_state.cash_out_discards > 0)
    {
        int rate = MAX(deck_money_per_discard(&g_game_state), 1);
        sprintf(str, "%d", g_game_state.cash_out_discards / rate);
        graphics_draw_text(font_big, str, x + 10.0f, y, 1.0f, UI_RED);
        sprintf(str, "Remaining Discards ($%d each)", rate);
        graphics_draw_text(font_small, str, x + 30.0f, y, 1.0f, COLOR_WHITE);
        game_draw_cash_out_money(x + w - 12.0f, y, g_game_state.cash_out_discards);
        y += 16.0f;
    }
    if (g_game_state.cash_out_jokers > 0)
    {
        graphics_draw_text(font_big, "Jokers", x + 10.0f, y, 1.0f, UI_FILTER);
        game_draw_cash_out_money(x + w - 12.0f, y, g_game_state.cash_out_jokers);
        y += 16.0f;
    }
    if (g_game_state.cash_out_tags > 0)
    {
        // Investment Tag is the only tag paying at the round evaluation: its sprite + condition
        game_draw_tag_icon(TAG_INVESTMENT, x + 10.0f, y - 2.0f, 14.0f, COLOR_WHITE);
        graphics_draw_text(font_small, "Defeat the Boss Blind", x + 30.0f, y, 1.0f, COLOR_WHITE);
        game_draw_cash_out_money(x + w - 12.0f, y, g_game_state.cash_out_tags);
        y += 16.0f;
    }
    if (g_game_state.cash_out_interest > 0)
    {
        sprintf(str, "%d", g_game_state.cash_out_interest);
        graphics_draw_text(font_big, str, x + 10.0f, y, 1.0f, UI_MONEY);
        int rate = cashout_to_the_moon_rate(game_util_get_real_joker_type_count(JOKER_TYPE_TO_THE_MOON));
        sprintf(str, "%d interest per $5 (%d max)", rate, rate * voucher_interest_cap(&g_game_state) / 5);
        graphics_draw_text(font_small, str, x + 30.0f, y, 1.0f, COLOR_WHITE);
        game_draw_cash_out_money(x + w - 12.0f, y, g_game_state.cash_out_interest);
    }
}

void game_draw_booster_items()
{
    draw_ui_rect(DRAW_BOOSTER_ITEMS_X - 2.0f, DRAW_BOOSTER_ITEMS_Y - 2.0f, DRAW_BOOSTER_ITEMS_WIDTH + 4.0f, CARD_HEIGHT + 4.0f, 4.0f, AREA_COLOR);

    for (int i = 0; i < g_game_state.shop.booster_total_items; i++)
    {
        if (g_game_state.shop.booster_items[i].available)
        {
            switch (g_game_state.shop.booster_items[i].type)
            {
                case ITEM_TYPE_CARD:
                    game_draw_card(&(g_game_state.shop.booster_items[i].info.card), NULL);
                    break;
                case ITEM_TYPE_JOKER:
                    game_draw_joker(&(g_game_state.shop.booster_items[i].info.joker));
                    break;
                case ITEM_TYPE_PLANET:
                    game_draw_planet(&(g_game_state.shop.booster_items[i].info.planet));
                    break;
                case ITEM_TYPE_TAROT:
                    game_draw_tarot(&(g_game_state.shop.booster_items[i].info.tarot));
                    break;
                case ITEM_TYPE_SPECTRAL:
                    game_draw_spectral(&(g_game_state.shop.booster_items[i].info.spectral));
                    break;
            }
        }
    }

    if (g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS)
    {
        if (g_game_state.highlighted_item > -1 && g_game_state.highlighted_item < g_game_state.shop.booster_total_items)
        {
            struct DrawObject *draw = &(g_game_state.shop.booster_items[g_game_state.highlighted_item].info.card.draw);
            game_draw_card_frame(draw);
            game_draw_item_button(draw, GAMEPAD_UI_RIGHT_TRIGGER, "Select", NULL, UI_GREEN, false);
            switch(g_game_state.shop.booster_items[g_game_state.highlighted_item].type)
            {
                case ITEM_TYPE_CARD:
                    game_draw_card_hint(&(g_game_state.shop.booster_items[g_game_state.highlighted_item].info.card));
                    break;
                case ITEM_TYPE_JOKER:
                    game_draw_joker_hint(&(g_game_state.shop.booster_items[g_game_state.highlighted_item].info.joker));
                    break;
                case ITEM_TYPE_PLANET:
                    game_draw_planet_hint(&(g_game_state.shop.booster_items[g_game_state.highlighted_item].info.planet));
                    break;
                case ITEM_TYPE_TAROT:
                    game_draw_tarot_hint(&(g_game_state.shop.booster_items[g_game_state.highlighted_item].info.tarot));
                    break;
                case ITEM_TYPE_SPECTRAL:
                    game_draw_spectral_hint(&(g_game_state.shop.booster_items[g_game_state.highlighted_item].info.spectral));
                    break;
            }
        }
    }
}


void game_draw_shop()
{
    game_draw_left_info();

    game_draw_deck();

    switch (g_game_state.sub_stage)
    {
        case GAME_SUBSTAGE_SHOP_MAIN:
        {
            float x = 106.0f;
            float y = 90.0f;

            draw_ui_rect(x - 2.0f, y - 2.0f, 304.0f, SCREEN_HEIGHT - y + 6.0f, 5.0f, ui_mix(UI_RED, UI_BLACK, 0.9f));
            draw_ui_rect(x, y, 300.0f, SCREEN_HEIGHT - y + 4.0f, 4.0f, ui_darken(UI_BLACK, 0.1f));

            draw_ui_button(x + 4.0f, y + 6.0f, 80.0f, 32.0f, UI_RED, g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND);
            graphics_draw_text_center(font_big, "Next", x + 44.0f, y + 14.5f, 1.0f, COLOR_WHITE);
            graphics_draw_text_center(font_big, "Round", x + 44.0f, y + 28.5f, 1.0f, COLOR_WHITE);

            draw_ui_button(x + 4.0f, y + 44.0f, 80.0f, 32.0f, UI_GREEN, g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_REROLL);
            graphics_draw_text_center(font_big, "Reroll", x + 44.0f, y + 52.5f, 1.0f, COLOR_WHITE);
            char str[16];
            sprintf(str, "$%d", game_util_get_reroll_cost());
            graphics_draw_text_center(font_big, str, x + 44.0f, y + 66.5f, 1.0f, COLOR_WHITE);

            draw_ui_rect(x + 90.0f, y + 4.0f, 206.0f, 82.0f, 4.0f, AREA_COLOR);
            game_draw_shop_singles();

            game_draw_shop_vouchers(x + 4.0f, y + 92.0f);

            draw_ui_rect(x + 120.0f, y + 92.0f, 176.0f, 84.0f, 4.0f, AREA_COLOR);
            game_draw_shop_boosters();

            game_draw_shop_selected_single();

            game_draw_shop_selected_booster();

            game_draw_shop_selected_voucher();

            break;
        }
        case GAME_SUBSTAGE_SHOP_BOOSTER_HAND:
        {
            game_draw_booster_hand();
        }
        case GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND:
        {
            float cx = DRAW_BOOSTER_ITEMS_X + (DRAW_BOOSTER_ITEMS_WIDTH / 2.0f);
            draw_ui_box(cx - 50.0f, DRAW_BOOSTER_ITEMS_Y + CARD_HEIGHT + 6.0f, 100.0f, 18.0f, UI_BLACK);
            graphics_draw_text_center(font_big, g_game_state.shop.opened_booster.size == BOOSTER_PACK_SIZE_MEGA ? "Choose 2" : "Choose 1",
                cx, DRAW_BOOSTER_ITEMS_Y + CARD_HEIGHT + 15.0f, 1.0f, COLOR_WHITE);

            game_draw_booster_items();

            break;
        }
    }

    game_draw_top_jokers();

    game_draw_consumables();

    switch (g_game_state.sub_stage)
    {
        case GAME_SUBSTAGE_SHOP_BOOSTER_HAND:
        {
            game_draw_booster_hand_selected_card();
            break;
        }
    }

    game_draw_score_number();
}

void game_draw_score_number()
{
    int active_idx[SCORE_POPUP_COUNT];
    float px[SCORE_POPUP_COUNT], py[SCORE_POPUP_COUNT];
    float pw[SCORE_POPUP_COUNT], ph[SCORE_POPUP_COUNT];
    uint32_t pcol[SCORE_POPUP_COUNT];
    int count = 0;

    for (int n = 0; n < SCORE_POPUP_COUNT; n++)
    {
        if (!g_game_state.score_number[n].show_score_number) continue;

        float x = 0.0f, y = 0.0f;
        if (g_game_state.score_number[n].fixed)
        {
            x = g_game_state.score_number[n].x;
            y = g_game_state.score_number[n].y;
        }
        else if (g_game_state.score_number[n].card != NULL)
        {
            x = g_game_state.score_number[n].card->draw.x + CARD_WIDTH / 2.0f;
            y = g_game_state.score_number[n].card->draw.y - 16.0f;
        }
        else
        {
            x = DRAW_HAND_X + DRAW_HAND_WIDTH / 2.0f;
            y = DRAW_PLAYED_CARDS_Y;
        }

        uint32_t color;
        switch (g_game_state.score_number[n].score_number_type)
        {
            case SCORE_NUMBER_ADD_CHIPS:
            case SCORE_NUMBER_TEXT_BLUE:
            case SCORE_NUMBER_TEXT_PLANET:   color = UI_BLUE;     break;
            case SCORE_NUMBER_ADD_MONEY:
            case SCORE_NUMBER_TEXT_MONEY:    color = UI_MONEY;    break;
            case SCORE_NUMBER_TEXT_TAROT:    color = UI_PURPLE;   break;
            case SCORE_NUMBER_TEXT_SPECTRAL: color = UI_SPECTRAL; break;
            case SCORE_NUMBER_TEXT_FILTER:   color = UI_FILTER;   break;
            case SCORE_NUMBER_TEXT_RED:
            default:                         color = UI_RED;      break;
        }

        const char *text = g_game_state.score_number[n].text;
        float pop = g_game_state.score_number[n].back_quad_scale;
        active_idx[count] = n;
        px[count] = x;
        py[count] = y;
        pw[count] = (graphics_get_text_width(font_big, text) + 12.0f) * pop;
        ph[count] = 18.0f * pop;
        pcol[count] = color;
        count++;
    }

    if (count == 0) return;

    popup_layout_boxes(px, py, pw, ph, count,
                       DRAW_LEFT_INFO_WIDTH + 2.0f, SCREEN_WIDTH - 2.0f,
                       2.0f, SCREEN_HEIGHT - 4.0f, 2.0f);

    for (int i = 0; i < count; i++)
    {
        const char *text = g_game_state.score_number[active_idx[i]].text;
        float x = px[i], y = py[i], bw = pw[i], bh = ph[i];
        draw_ui_rect(x - bw / 2.0f + 1.0f, y - bh / 2.0f + 3.0f, bw, bh, 4.0f, UI_SHADOW);
        draw_ui_box(x - bw / 2.0f, y - bh / 2.0f, bw, bh, pcol[i]);
        graphics_draw_text_center(font_big, text, x, y, 1.0f, COLOR_WHITE);
    }
}

#define END_GAME_WIDTH 280
#define END_GAME_HEIGHT 228

// Button with its gamepad prompt on the left, label centred in the rest.
static void game_draw_prompt_button(float x, float y, float w, float h, int gamepad_ui, const char *label, uint32_t color)
{
    draw_ui_button(x, y, w, h, color, false);
    graphics_set_texture(tex_gamepad_ui, GRAPHICS_TEXTURE_FILTER_LINEAR);
    graphics_draw_quad(x + 2.0f, y + (h - 16.0f) / 2.0f, 16.0f, 16.0f,
        g_gamepad_ui_text_coords[gamepad_ui].x, g_gamepad_ui_text_coords[gamepad_ui].y, 32, 32, COLOR_WHITE);
    graphics_draw_text_center(font_big, label, x + 18.0f + (w - 18.0f) / 2.0f, y + h / 2.0f, 1.0f, COLOR_WHITE);
}

void game_draw_end_game_info(const char *title, int color, bool you_win)
{
    static const char *labels[] = { "Best Hand", "Most Played Hand", "Cards Played", "Cards Discarded", "Cards Purchased", "Times Rerolled" };
    char str[32];

    float x = (SCREEN_WIDTH - END_GAME_WIDTH) / 2.0f;
    float y = (SCREEN_HEIGHT - END_GAME_HEIGHT) / 2.0f;
    game_draw_panel(x, y, END_GAME_WIDTH, END_GAME_HEIGHT);

    y += 14.0f;
    graphics_draw_text_center(font_huge, title, SCREEN_WIDTH / 2.0f, y + 2.0f, 1.0f, color);

    y += 26.0f;
    float half = END_GAME_WIDTH / 2.0f;
    sprintf(str, "%d", g_game_state.ante);
    game_draw_stat_row(x + 6.0f, y, half - 9.0f, "Ante", str, UI_FILTER);
    sprintf(str, "%d", g_game_state.round);
    game_draw_stat_row(x + half + 3.0f, y, half - 9.0f, "Round", str, UI_FILTER);

    for (int i = 0; i < 6; i++)
    {
        y += 22.0f;
        switch (i)
        {
            case 0: format_score(g_game_state.stats.max_score, str, sizeof(str)); break;
            case 1: snprintf(str, sizeof(str), "%s", g_poker_hand_names[g_game_state.stats.most_played_poker_hand]); break;
            case 2: sprintf(str, "%d", g_game_state.stats.cards_played); break;
            case 3: sprintf(str, "%d", g_game_state.stats.cards_discarded); break;
            case 4: sprintf(str, "%d", g_game_state.stats.cards_purchased); break;
            case 5: sprintf(str, "%d", g_game_state.stats.times_rerolled); break;
        }
        game_draw_stat_row(x + 6.0f, y, END_GAME_WIDTH - 12.0f, labels[i], str, i == 0 ? UI_RED : COLOR_WHITE);
    }

    y += 28.0f;
    if (you_win)
    {
        // create_UIBox_win: "New Run" beside "Endless Mode"
        game_draw_prompt_button(x + 8.0f, y, half - 12.0f, 20.0f, GAMEPAD_UI_CROSS, "New Run", UI_RED);
        game_draw_prompt_button(x + half + 4.0f, y, half - 12.0f, 20.0f, GAMEPAD_UI_CIRCLE, "Endless Mode", UI_BLUE);
    }
    else
    {
        game_draw_prompt_button(x + (END_GAME_WIDTH - 100.0f) / 2.0f, y, 100.0f, 20.0f, GAMEPAD_UI_CROSS, "New Run", UI_RED);
    }
}

void game_draw_you_win_panel()
{
    game_draw_end_game_info("YOU WIN!", COLOR_LIGHT_BLUE, true);
}

void game_draw_game_over_panel()
{
    game_draw_end_game_info("GAME OVER", COLOR_LIGHT_RED, false);
}

void game_draw_ingame()
{
    game_draw_left_info();

    game_draw_deck();

    game_draw_top_jokers();

    game_draw_consumables();

    switch (g_game_state.sub_stage)
    {
        case GAME_SUBSTAGE_INGAME_PICK_HAND:
        {
            game_draw_boss_banner();
            game_draw_ingame_hand();
            break;
        }
        case GAME_SUBSTAGE_INGAME_WON:
        {
            game_draw_cash_out_panel();
            break;
        }
        case GAME_SUBSTAGE_INGAME_WON_END:
        {
            game_draw_you_win_panel();
            break;
        }
        case GAME_SUBSTAGE_INGAME_LOST_END:
        {
            game_draw_game_over_panel();
            break;
        }
    }

    game_draw_score_number();
}

void game_draw_blind_select()
{
    char str[24];

    game_draw_left_info();

    game_draw_deck();

    static float reward_label_w = -1.0f;
    if (reward_label_w < 0.0f) reward_label_w = graphics_get_text_width(font_small, "Reward: ");

    for (int i = 0; i < 3; i++)
    {
        struct BlindType *blind_type = &g_game_state.current_blinds[i];
        bool current = i == g_game_state.blind;
        float x = 102.0f + 105.0f * i;
        float y = current ? 90.0f : 92.0f;
        const float w = 102.0f;
        float cx = x + w / 2.0f;
        uint32_t blind_dark = ui_mix(blind_type->color, UI_BLACK, 0.4f);
        // Small/Big carry the tag their skip gives; a passed blind has nothing left to skip.
        bool skippable = !blind_type->boss && i < 2 && i >= g_game_state.blind;

        draw_ui_rect(x - 2.0f, y - 2.0f, w + 4.0f, SCREEN_HEIGHT - y + 8.0f, 5.0f, current ? blind_type->color : UI_L_BLACK);
        draw_ui_rect(x, y, w, SCREEN_HEIGHT - y + 6.0f, 4.0f, ui_darken(UI_BLACK, 0.1f));

        const char *state = current ? "Select" : (i < g_game_state.blind ? "Defeated" : "Upcoming");
        draw_ui_button(x + 6.0f, y + 4.0f, w - 12.0f, 14.0f, current ? UI_ORANGE : UI_GREY,
            current && g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND);
        graphics_draw_text_center(font_big, state, cx, y + 11.0f, 1.0f, COLOR_WHITE);

        draw_ui_box(x + 3.0f, y + 21.0f, w - 6.0f, 14.0f, blind_type->color);
        graphics_draw_text_center(font_big, game_util_get_blind_name(i), cx, y + 28.0f, 1.0f, COLOR_WHITE);

        game_draw_blind_chip(blind_type, cx - 9.0f, y + 38.0f, 18.0f);

        // Up to 4 wrapped lines: the boss effect, or for Small/Big the description of the tag
        // (Small/Big have no blind text, and there is no hover on the PSP to show the tag popup);
        // a tag text that needs more than 3 lines shows the tag name instead.
        static struct {
            int blind_type, tag_type, orbital_hand, ox_hand, lines;
            bool skippable, valid;
            char desc[128];
        } desc_cache[3];
        int tag_t = skippable ? g_game_state.blind_tags[i].type : -1;
        int orb_h = skippable ? g_game_state.blind_tags[i].orbital_hand : -1;
        int ox_h = g_game_state.blind_state.ox_most_played_hand;
        if (!desc_cache[i].valid || desc_cache[i].blind_type != blind_type->type ||
            desc_cache[i].skippable != skippable || desc_cache[i].tag_type != tag_t ||
            desc_cache[i].orbital_hand != orb_h || desc_cache[i].ox_hand != ox_h)
        {
            if (skippable) game_get_tag_description(&g_game_state.blind_tags[i], desc_cache[i].desc, sizeof(desc_cache[i].desc));
            else game_get_blind_description(blind_type, desc_cache[i].desc, sizeof(desc_cache[i].desc));
            desc_cache[i].lines = game_draw_wrapped_text_center(desc_cache[i].desc, cx, 0.0f, w - 6.0f, 12.0f, 0, false);
            if (skippable && desc_cache[i].lines > 3)
            {
                snprintf(desc_cache[i].desc, sizeof(desc_cache[i].desc), "%s", g_tag_defs[tag_t].name);
                desc_cache[i].lines = game_draw_wrapped_text_center(desc_cache[i].desc, cx, 0.0f, w - 6.0f, 12.0f, 0, false);
            }
            desc_cache[i].blind_type = blind_type->type;
            desc_cache[i].skippable = skippable;
            desc_cache[i].tag_type = tag_t;
            desc_cache[i].orbital_hand = orb_h;
            desc_cache[i].ox_hand = ox_h;
            desc_cache[i].valid = true;
        }
        float desc_y = desc_cache[i].lines >= 4 ? y + 62.5f : y + 66.0f;
        float desc_lh = desc_cache[i].lines >= 4 ? 12.0f : 12.5f;
        game_draw_wrapped_text_center(desc_cache[i].desc, cx, desc_y, w - 6.0f, desc_lh, skippable ? UI_JOKER_GREY : COLOR_WHITE, true);

        draw_ui_rect(x + 2.0f, y + 108.0f, w - 4.0f, 36.0f, 3.0f, blind_dark);
        graphics_draw_text_center(font_small, "Score at least", cx, y + 115.5f, 1.0f, COLOR_WHITE);
        format_score(game_util_get_blind_score(i), str, sizeof(str));
        game_draw_number(str, cx, y + 132.5f, w - 8.0f, UI_RED);

        int reward = MIN(challenge_blind_reward(challenge_active(), i, blind_type->cash_out_blind), (int)sizeof(str) - 1);
        if (reward <= 5)
        {
            memset(str, '$', reward);
            str[reward] = '\0';
        }
        else
        {
            sprintf(str, "$%d", reward);
        }
        float val_w = graphics_get_text_width(font_small, str);
        float reward_w = reward_label_w + val_w;
        graphics_draw_text(font_small, "Reward: ", cx - reward_w / 2.0f, y + 147.0f, 1.0f, COLOR_WHITE);
        graphics_draw_text(font_small, str, cx + reward_w / 2.0f - val_w, y + 147.0f, 1.0f, UI_MONEY);

        if (skippable)
        {
            // create_UIBox_blind_tag: the tag sprite beside a "Skip Blind" button (TRIANGLE)
            float row = y + 161.0f;
            game_draw_tag_icon(g_game_state.blind_tags[i].type, x + 3.0f, row, 15.0f, COLOR_WHITE);
            draw_ui_button(x + 20.0f, row, w - 23.0f, 15.0f, current ? UI_RED : UI_GREY, false);
            graphics_set_texture(tex_gamepad_ui, GRAPHICS_TEXTURE_FILTER_LINEAR);
            graphics_draw_quad(x + 22.0f, row + 1.5f, 12.0f, 12.0f,
                g_gamepad_ui_text_coords[GAMEPAD_UI_TRIANGLE].x, g_gamepad_ui_text_coords[GAMEPAD_UI_TRIANGLE].y, 32, 32, COLOR_WHITE);
            graphics_draw_text_center(font_small, "Skip Blind", x + 34.0f + (w - 36.0f) / 2.0f, row + 7.5f, 1.0f, COLOR_WHITE);
        }

        if (!current)
        {
            draw_ui_rect(x - 2.0f, y - 2.0f, w + 4.0f, SCREEN_HEIGHT - y + 8.0f, 5.0f, 0x70000000);
        }
    }

    game_draw_top_jokers();

    game_draw_consumables();

    game_draw_score_number();
}

int inner_game_draw_offscreen_deck_info_rank_func(const void *a, const void *b)
{
    struct Card *card_a = *((struct Card **)a);
    struct Card *card_b = *((struct Card **)b);

    if (card_a == NULL) return 1;
    if (card_b == NULL) return -1;

    int rank_a = card_a->enhancement == CARD_ENHANCEMENT_STONE ? -1 : card_a->rank;
    int rank_b = card_b->enhancement == CARD_ENHANCEMENT_STONE ? -1 : card_b->rank;

    return rank_b - rank_a;
}

void game_draw_offscreen_deck_info()
{
    graphics_set_offscreen_render_target();

    graphics_draw_solid_quad(0, 0, DRAW_DECK_INFO_WIDTH, DRAW_DECK_INFO_HEIGHT, UI_L_BLACK);
    graphics_draw_solid_quad(2, 2, DRAW_DECK_INFO_WIDTH - 4.0f, DRAW_DECK_INFO_HEIGHT - 4.0f, UI_BLACK);

    for (int i = 0; i < 4; i++)
    {
        g_game_state.deck_info.card_count[i] = 0;
    }

    for (int j = 0; j < CARD_RANK_COUNT; j++) { g_game_state.deck_info.rank_count[j] = 0; g_game_state.deck_info.effective_rank_count[j] = 0; }
    for (int j = 0; j < 4; j++) { g_game_state.deck_info.suit_count[j] = 0; g_game_state.deck_info.effective_suit_count[j] = 0; }

    g_game_state.deck_info.face_count = 0;
    g_game_state.deck_info.effective_face_count = 0;
    g_game_state.deck_info.number_count = 0;
    g_game_state.deck_info.effective_number_count = 0;

    for (int i = 0; i < (g_game_state.deck_info.partial ? g_game_state.current_deck.card_count : g_game_state.full_deck.card_count); i++)
    {
        struct Card *card = g_game_state.full_deck.cards[i];
        if (g_game_state.deck_info.partial)
        {
            card = g_game_state.current_deck.cards[i];
        }

        for (int j = 0; j < CARD_RANK_COUNT; j++)
        {
            if (card->rank == j)
            {
                g_game_state.deck_info.rank_count[j]++;
            }

            if (game_util_is_card_rank(card, j))
            {
                g_game_state.deck_info.effective_rank_count[j]++;
            }
        }

        for (int j = 0; j < 4; j++)
        {
            if (card->suit == j)
            {
                g_game_state.deck_info.suit_count[j]++;
            }

            if (game_util_is_card_suit(card, j))
            {
                g_game_state.deck_info.effective_suit_count[j]++;
            }
        }

        if (card->rank == CARD_RANK_JACK || card->rank == CARD_RANK_QUEEN || card->rank == CARD_RANK_KING)
        {
            g_game_state.deck_info.face_count++;
        }
        else
        {
            g_game_state.deck_info.number_count++;
        }

        if (game_util_is_card_face(card))
        {
            g_game_state.deck_info.effective_face_count++;
        }
        else
        {
            g_game_state.deck_info.effective_number_count++;
        }
    }

    for (int i = 0; i < g_game_state.full_deck.card_count; i++)
    {
        struct Card *card = g_game_state.full_deck.cards[i];

        g_game_state.deck_info.cards[card->suit][g_game_state.deck_info.card_count[card->suit]] = card;
        g_game_state.deck_info.card_count[card->suit]++;
    }

    for (int i = 0; i < 4; i++)
    {
        qsort((void*)(g_game_state.deck_info.cards[i]), g_game_state.deck_info.card_count[i], sizeof(struct Card *), inner_game_draw_offscreen_deck_info_rank_func);
    }

    bool in_current_deck = false;

    g_freeze_cards = true;

    for (int i = 0; i < 4; i++)
    {
        for (int j = 0; j < g_game_state.deck_info.card_count[i]; j++)
        {
            struct Card *card = g_game_state.deck_info.cards[i][j];
            struct DrawObject *draw = &(g_game_state.deck_info.draw[i][j]);
            game_init_draw_object(draw);
            draw->x = game_util_get_item_position(j, g_game_state.deck_info.card_count[i], 90.0f, DRAW_DECK_INFO_WIDTH - 96.0f, CARD_WIDTH);
            draw->y = 6.0f + 50.0f * i;

            game_draw_card(card, draw);

            in_current_deck = false;
            for(int w = 0; w < g_game_state.current_deck.card_count; w++)
            {
                if (g_game_state.current_deck.cards[w] == card)
                {
                    in_current_deck = true;
                    break;
                }
            }

            g_game_state.deck_info.in_current_deck[i][j] = in_current_deck;

            if (g_game_state.deck_info.partial && !in_current_deck)
            {
                graphics_set_texture(tex_enhancers, GRAPHICS_TEXTURE_FILTER_LINEAR);
                graphics_draw_quad(draw->x, draw->y, CARD_WIDTH, CARD_HEIGHT, g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].x, g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].y, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, 0xC0FFFFFF & COLOR_DARK_GREY);
            }

            draw->x += (SCREEN_WIDTH - DRAW_DECK_INFO_WIDTH) / 2.0f;
            draw->y += (SCREEN_HEIGHT - DRAW_DECK_INFO_HEIGHT) / 2.0f;
        }
    }

    graphics_unset_offscreen_render_target();
}

// void game_draw_deck_draw_cards()
// {
//     float left = (SCREEN_WIDTH - DRAW_DECK_INFO_WIDTH) / 2.0f;
//     float top = (SCREEN_HEIGHT - DRAW_DECK_INFO_HEIGHT) / 2.0f;

//     graphics_draw_solid_quad(left + 0, top + 0, DRAW_DECK_INFO_WIDTH, DRAW_DECK_INFO_HEIGHT, COLOR_DARK_GREY_2);
//     graphics_draw_solid_quad(left + 2, top + 2, DRAW_DECK_INFO_WIDTH - 4.0f, DRAW_DECK_INFO_HEIGHT - 4.0f, COLOR_DARK_GREY);

//     for (int i = 0; i < 4; i++)
//     {
//         for (int j = 0; j < g_game_state.deck_info.card_count[i]; j++)
//         {
//             struct Card *card = g_game_state.deck_info.cards[i][j];
//             struct DrawObject *draw = &(g_game_state.deck_info.draw[i][j]);

//             game_draw_card(card, draw);

//             if (g_game_state.deck_info.partial && !g_game_state.deck_info.in_current_deck[i][j])
//             {
//                 graphics_set_texture(tex_enhancers, GRAPHICS_TEXTURE_FILTER_LINEAR);
//                 graphics_draw_quad(draw->x, draw->y, CARD_WIDTH, CARD_HEIGHT, g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].x, g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].y, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, 0xC0FFFFFF & COLOR_DARK_GREY);
//             }
//         }
//     }
// }

void game_draw_deck_info()
{
    char str[16];
    float left = (SCREEN_WIDTH - DRAW_DECK_INFO_WIDTH) / 2.0f;
    float top = (SCREEN_HEIGHT - DRAW_DECK_INFO_HEIGHT) / 2.0f;

    graphics_set_texture(-2, 0);
    graphics_draw_quad(left, top, DRAW_DECK_INFO_WIDTH, DRAW_DECK_INFO_HEIGHT, 0, 0, DRAW_DECK_INFO_WIDTH, DRAW_DECK_INFO_HEIGHT, COLOR_WHITE);

    graphics_draw_solid_quad(left + 4.0f, top + 5.0f, 82.0f, 16.0f, COLOR_DARK_GREY_2);
    if (g_game_state.deck_info.partial)
    {
        graphics_draw_text_center(font_small, "Remaining", left + 36.5f, top + 13.0f, 1.0f, COLOR_WHITE);
    }
    else
    {
        graphics_draw_text_center(font_small, "Full", left + 36.5f, top + 13.0f, 1.0f, COLOR_WHITE);
    }
    graphics_set_texture(tex_gamepad_ui, GRAPHICS_TEXTURE_FILTER_LINEAR);
    graphics_draw_quad(left + 69.0f, top + 6.0f, 14.0f, 14.0f, g_gamepad_ui_text_coords[GAMEPAD_UI_LEFT_TRIGGER].x, g_gamepad_ui_text_coords[GAMEPAD_UI_LEFT_TRIGGER].y, 32, 32, COLOR_WHITE);

    graphics_draw_solid_quad(left + 4.0f, top + 24.0f, 82.0f, 16.0f, COLOR_DARK_GREY_2);
    if (g_game_state.deck_info.effective)
    {
        graphics_draw_text_center(font_small, "Effective", left + 36.5f, top + 32.0f, 1.0f, COLOR_LIGHT_BLUE);
    }
    else
    {
        graphics_draw_text_center(font_small, "Base", left + 36.5f, top + 32.0f, 1.0f, COLOR_WHITE);
    }
    graphics_set_texture(tex_gamepad_ui, GRAPHICS_TEXTURE_FILTER_LINEAR);
    graphics_draw_quad(left + 69.0f, top + 25.0f, 14.0f, 14.0f, g_gamepad_ui_text_coords[GAMEPAD_UI_RIGHT_TRIGGER].x, g_gamepad_ui_text_coords[GAMEPAD_UI_RIGHT_TRIGGER].y, 32, 32, COLOR_WHITE);

    float suit_left = 59.0f;
    float suit_top = 49.0f;

    int c = 0;
    for (int i = CARD_RANK_COUNT - 1; i >= 0; i--, c++)
    {
        graphics_draw_solid_quad(left + suit_left - 9.0f, top + suit_top - 6.5f + c * 14.0f, 18.0f, 13.0f, COLOR_DARK_GREY_2);
        graphics_draw_text_center(font_small, g_short_rank_name[i], left + suit_left, top + suit_top + c * 14.0f, 1.0f, COLOR_LIGHT_GREY);
        if (g_game_state.deck_info.effective)
        {
            sprintf(str, "%d", g_game_state.deck_info.effective_rank_count[i]);
        }
        else
        {
            sprintf(str, "%d", g_game_state.deck_info.rank_count[i]);
        }
        graphics_draw_text_center(font_small, str, left + suit_left + 19.0f, top + suit_top + c * 14.0f, 1.0f, g_game_state.deck_info.effective ? COLOR_LIGHT_BLUE : COLOR_WHITE);
    }

    float other_left = 8.0f;
    float other_top = 54.0f;

    for (int i = 0; i < UI_ASSETS_COUNT - 2; i++)
    {
        graphics_draw_solid_quad(left + other_left - 2.0f, top + other_top - 2.0f + i * 28.0f, 22.0f, 22.0f, COLOR_LIGHT_GREY_2);
        graphics_set_texture(tex_ui_assets, GRAPHICS_TEXTURE_FILTER_NEAREST);

        int asset = i+2;
        if (asset == 5) { asset = 6; }
        else if (asset == 6) { asset = 5; }
        graphics_draw_quad(left + other_left, top + other_top + i * 28.0f, 18, 18, g_ui_assets_tex_coords[asset].x, g_ui_assets_tex_coords[asset].y, 18, 18, COLOR_WHITE);
        if (g_game_state.deck_info.effective)
        {
            if (i == 0) { sprintf(str, "%d", g_game_state.deck_info.effective_face_count); }
            else if (i == 1) { sprintf(str, "%d", g_game_state.deck_info.effective_number_count); }
            else { sprintf(str, "%d", g_game_state.deck_info.effective_suit_count[i - 2]); }
        }
        else
        {
            if (i == 0) { sprintf(str, "%d", g_game_state.deck_info.face_count); }
            else if (i == 1) { sprintf(str, "%d", g_game_state.deck_info.number_count); }
            else { sprintf(str, "%d", g_game_state.deck_info.suit_count[i - 2]); }
        }
        graphics_draw_text_center(font_small, str, left + other_left + 31.0f, top + other_top + i * 28.0f + 9.0f, 1.0f, g_game_state.deck_info.effective ? COLOR_LIGHT_BLUE : COLOR_WHITE);
    }

    if (g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_DECK_INFO_CARD)
    {
        g_freeze_cards = true;
        game_draw_card(&g_game_state.deck_info.current_card, NULL);
        if (g_game_state.deck_info.partial && !g_game_state.deck_info.in_current_deck[g_game_state.deck_info.current_card_y][g_game_state.deck_info.current_card_x])
        {
            graphics_set_texture(tex_enhancers, GRAPHICS_TEXTURE_FILTER_LINEAR);
            graphics_draw_quad(g_game_state.deck_info.current_card.draw.x, g_game_state.deck_info.current_card.draw.y, CARD_WIDTH, CARD_HEIGHT, g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].x, g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].y, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, 0xC0FFFFFF & COLOR_DARK_GREY);
        }
        game_draw_card_frame(&(g_game_state.deck_info.current_card.draw));
        game_draw_card_hint(&g_game_state.deck_info.current_card);
    }

    draw_ui_button((SCREEN_WIDTH - 56.0f) / 2.0f, 237.0f, 56.0f, 16.0f, UI_ORANGE, g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_DECK_INFO_CLOSE);
    graphics_draw_text_center(font_big, "Back", SCREEN_WIDTH / 2.0f, 245.0f, 1.0f, COLOR_WHITE);

}

#define RUN_INFO_W 344.0f
#define RUN_INFO_H 254.0f

static void game_draw_run_info_hands(float left, float top)
{
    char str[16];
    for (int i = 1; i < GAME_POKER_HAND_COUNT; i++)
    {
        float row = top + 24.0f + 17.5f * (i - 1);
        draw_ui_rect(left + 4.0f, row, RUN_INFO_W - 8.0f, 15.0f, 3.0f, UI_L_BLACK);
        draw_ui_rect(left + 6.0f, row + 1.0f, 42.0f, 13.0f, 3.0f, COLOR_WHITE);
        sprintf(str, "lvl.%d", g_game_state.poker_hand_level[i]);
        graphics_draw_text_center(font_small, str, left + 27.0f, row + 7.5f, 1.0f, UI_TEXT_DARK);

        graphics_draw_text(font_big, g_poker_hand_names[i], left + 54.0f, row + 2.0f, 1.0f, COLOR_WHITE);

        draw_ui_rect(left + 170.0f, row + 1.0f, 52.0f, 13.0f, 3.0f, UI_BLUE);
        sprintf(str, "%d", g_game_state.poker_hand_base_chips[i]);
        graphics_draw_text_center(font_big, str, left + 196.0f, row + 7.5f, 1.0f, COLOR_WHITE);
        graphics_draw_text_center(font_big, "X", left + 229.0f, row + 7.5f, 1.0f, UI_RED);
        draw_ui_rect(left + 236.0f, row + 1.0f, 52.0f, 13.0f, 3.0f, UI_RED);
        sprintf(str, "%d", g_game_state.poker_hand_base_mult[i]);
        graphics_draw_text_center(font_big, str, left + 262.0f, row + 7.5f, 1.0f, COLOR_WHITE);

        sprintf(str, "#%d", g_game_state.stats.poker_hands_played[i]);
        graphics_draw_text_center(font_small, str, left + 314.0f, row + 7.5f, 1.0f, UI_FILTER);
    }
}

// G.UIDEF.current_blinds: this ante's three blinds with chip, target, reward and the boss
// effect (or the tag a Small/Big skip gives).
static void game_draw_run_info_blinds(float left, float top)
{
    char str[24];
    static float reward_w = -1.0f;
    if (reward_w < 0.0f) reward_w = graphics_get_text_width(font_small, "Reward:");
    for (int i = 0; i < 3; i++)
    {
        struct BlindType *blind_type = &g_game_state.current_blinds[i];
        float row = top + 24.0f + 69.0f * i;
        draw_ui_rect(left + 4.0f, row, RUN_INFO_W - 8.0f, 66.0f, 4.0f, i == g_game_state.blind ? blind_type->color : UI_L_BLACK);
        draw_ui_rect(left + 6.0f, row + 2.0f, RUN_INFO_W - 12.0f, 62.0f, 3.0f, ui_darken(UI_BLACK, 0.1f));

        game_draw_blind_chip(blind_type, left + 10.0f, row + 17.0f, 32.0f);

        draw_ui_box(left + 48.0f, row + 4.0f, 104.0f, 14.0f, blind_type->color);
        graphics_draw_text_center(font_big, game_util_get_blind_name(i), left + 100.0f, row + 11.0f, 1.0f, COLOR_WHITE);
        graphics_draw_text(font_small, "Score at least", left + 48.0f, row + 21.0f, 1.0f, COLOR_WHITE);
        format_score(game_util_get_blind_score(i), str, sizeof(str));
        graphics_draw_text(font_big, str, left + 48.0f, row + 35.0f, 1.0f, UI_RED);
        int reward = MIN(challenge_blind_reward(challenge_active(), i, blind_type->cash_out_blind), (int)sizeof(str) - 1);
        if (reward <= 5)
        {
            memset(str, '$', reward);
            str[reward] = 0;
        }
        else
        {
            sprintf(str, "$%d", reward);
        }
        graphics_draw_text(font_small, "Reward:", left + 48.0f, row + 49.0f, 1.0f, COLOR_WHITE);
        graphics_draw_text(font_small, str, left + 51.0f + reward_w, row + 49.0f, 1.0f, UI_MONEY);

        char desc[128];
        float desc_y = row + 18.0f;
        if (!blind_type->boss && i < 2)
        {
            game_draw_tag_icon(g_game_state.blind_tags[i].type, left + 162.0f, row + 4.0f, 18.0f, COLOR_WHITE);
            graphics_draw_text(font_big, g_tag_defs[g_game_state.blind_tags[i].type].name, left + 184.0f, row + 7.0f, 1.0f, UI_FILTER);
            game_get_tag_description(&g_game_state.blind_tags[i], desc, sizeof(desc));
            desc_y = row + 29.0f;
        }
        else
        {
            game_get_blind_description(blind_type, desc, sizeof(desc));
        }
        game_draw_wrapped_text_center(desc, left + 248.0f, desc_y, 166.0f, 12.5f, COLOR_WHITE, true);
    }
}

// G.UIDEF.used_vouchers: every redeemed voucher, in voucher order, as small cards.
static void game_draw_run_info_vouchers(float left, float top)
{
    const float w = 33.0f, h = 45.0f;
    int n = 0;
    for (int type = 0; type < VOUCHER_TYPE_COUNT; type++)
    {
        if (!voucher_is_owned(&g_game_state, type)) continue;
        float x = left + 16.0f + (n % 8) * 39.0f;
        float y = top + 28.0f + (n / 8) * 50.0f;
        int u, v;
        game_bind_voucher(type, &u, &v);
        graphics_draw_quad(x + 1.0f, y + 2.0f, w, h, u, v, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, CARD_SHADOW_COLOR);
        graphics_draw_quad(x, y, w, h, u, v, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, COLOR_WHITE);
        n++;
    }
    if (n == 0)
    {
        graphics_draw_text_center(font_small, "No Vouchers redeemed this run", SCREEN_WIDTH / 2.0f, top + 115.0f, 1.0f, UI_JOKER_GREY);
    }
}

void game_draw_run_info()
{
    static const char *tabs[3] = { "Poker Hands", "Blinds", "Vouchers" };
    float left = (SCREEN_WIDTH - RUN_INFO_W) / 2.0f;
    float top = (SCREEN_HEIGHT - RUN_INFO_H) / 2.0f;
    int tab = CLAMP(g_run_info_tab, 0, 2);

    game_draw_panel(left, top, RUN_INFO_W, RUN_INFO_H);

    // create_tabs: L / R cycle the tab row, the chosen tab is the red one
    const float tab_w = 94.0f, tab_y = top + 5.0f;
    float tabs_x = SCREEN_WIDTH / 2.0f - 1.5f * tab_w - 4.0f;
    graphics_set_texture(tex_gamepad_ui, GRAPHICS_TEXTURE_FILTER_LINEAR);
    graphics_draw_quad(tabs_x - 21.0f, tab_y - 1.0f, 17.0f, 17.0f, g_gamepad_ui_text_coords[GAMEPAD_UI_LEFT_TRIGGER].x, g_gamepad_ui_text_coords[GAMEPAD_UI_LEFT_TRIGGER].y, 32, 32, COLOR_WHITE);
    graphics_draw_quad(tabs_x + 3.0f * (tab_w + 4.0f) + 1.0f, tab_y - 1.0f, 17.0f, 17.0f, g_gamepad_ui_text_coords[GAMEPAD_UI_RIGHT_TRIGGER].x, g_gamepad_ui_text_coords[GAMEPAD_UI_RIGHT_TRIGGER].y, 32, 32, COLOR_WHITE);
    for (int i = 0; i < 3; i++)
    {
        float tx = tabs_x + i * (tab_w + 4.0f);
        draw_ui_box(tx, tab_y, tab_w, 15.0f, i == tab ? UI_RED : UI_L_BLACK);
        graphics_draw_text_center(i == tab ? font_big : font_small, tabs[i], tx + tab_w / 2.0f, tab_y + 7.5f, 1.0f, COLOR_WHITE);
    }

    switch (tab)
    {
        case 0: game_draw_run_info_hands(left, top); break;
        case 1: game_draw_run_info_blinds(left, top); break;
        case 2: game_draw_run_info_vouchers(left, top); break;
    }

    float back_y = top + RUN_INFO_H - 19.0f;
    draw_ui_button((SCREEN_WIDTH - 56.0f) / 2.0f, back_y, 56.0f, 15.0f, UI_ORANGE, g_game_state.input_focused_zone == INPUT_FOCUSED_ZONE_RUN_INFO_CLOSE);
    graphics_draw_text_center(font_big, "Back", SCREEN_WIDTH / 2.0f, back_y + 7.5f, 1.0f, COLOR_WHITE);
}

void game_draw_debug_info()
{
    g_time++;
#ifdef DEBUG
    draw_ui_debug_overlay();
#endif
}

// ease_background_colour_blind (common_events.lua): new/special colour + contrast per state,
// expanded like ease_background_colour into the shader's C (colour_1), L (colour_2), D (colour_3).
static void game_draw_background()
{
    struct BlindType *blind = &g_game_state.current_blinds[g_game_state.blind];
    uint32_t new_colour = UI_BLIND_SMALL;
    uint32_t special = 0;
    float contrast = 1.0f;

    bool in_booster = g_game_state.stage == GAME_STAGE_SHOP &&
        (g_game_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND || g_game_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND);
    if (in_booster)
    {
        switch (g_game_state.shop.opened_booster.type)
        {
            case BOOSTER_PACK_TYPE_ARCANA:    new_colour = UI_PURPLE; special = ui_darken(UI_BLACK, 0.2f); contrast = 1.5f; break;
            case BOOSTER_PACK_TYPE_SPECTRAL:  new_colour = UI_SPECTRAL; special = ui_darken(UI_BLACK, 0.2f); contrast = 2.0f; break;
            case BOOSTER_PACK_TYPE_STANDARD:  new_colour = ui_darken(UI_BLACK, 0.2f); special = UI_RED; contrast = 3.0f; break;
            case BOOSTER_PACK_TYPE_BUFFOON:   new_colour = UI_FILTER; special = UI_BLACK; contrast = 2.0f; break;
            case BOOSTER_PACK_TYPE_CELESTIAL: new_colour = UI_BLACK; contrast = 3.0f; break;
        }
    }
    else if (blind->showdown)
    {
        draw_ui_background(UI_RED, UI_BLUE, ui_darken(UI_BLACK, 0.4f), 3.0f, g_time);
        return;
    }
    else if (blind->boss)
    {
        new_colour = ui_lighten(ui_mix(blind->color, UI_BLACK, 0.3f), 0.1f);
        special = blind->color;
        contrast = 2.0f;
    }

    uint32_t c = special ? special : ui_scale(new_colour, 0.9f);
    uint32_t l = ui_scale(new_colour, 1.3f);
    uint32_t d = ui_scale(new_colour, special ? 0.4f : 0.7f);
    draw_ui_background(c, l, d, contrast, g_time);
}

static void game_draw_reorder_hints(void)
{
    if (g_game_state.sub_stage == GAME_SUBSTAGE_DECK_INFO ||
        g_game_state.sub_stage == GAME_SUBSTAGE_RUN_INFO ||
        g_game_state.sub_stage == GAME_SUBSTAGE_INGAME_LOST_END ||
        g_game_state.sub_stage == GAME_SUBSTAGE_INGAME_WON_END)
    {
        return;
    }

    // Only while a card is held: every gameplay screen keeps live HUD (Run Info, Sort, Skip Blind,
    // deck count) in the bottom 20 px, and a pick-up locks all of it until Drop/Cancel.
    if (g_game_state.moving_card)
    {
        static const struct UiPrompt moving_prompts[] = {
            { { UI_ICON_LEFT, UI_ICON_RIGHT }, "Move" },   // unused slots zero-fill to UI_ICON_NONE
            { { UI_ICON_CROSS }, "Drop" },
            { { UI_ICON_CIRCLE }, "Cancel" }
        };
        draw_ui_prompt_bar(moving_prompts, 3);
    }
}

void game_draw_board(void)
{
    game_draw_background();

    switch (g_game_state.stage)
    {
        case GAME_STAGE_BLINDS:
            game_draw_blind_select();
            break;
        case GAME_STAGE_INGAME:
            game_draw_ingame();
            break;
        case GAME_STAGE_SHOP:
        {
            game_draw_shop();
            break;
        }
    }

    if (g_game_state.sub_stage == GAME_SUBSTAGE_DECK_INFO)
    {
        game_draw_deck_info();
    }

    if (g_game_state.sub_stage == GAME_SUBSTAGE_RUN_INFO)
    {
        game_draw_run_info();
    }

    game_draw_reorder_hints();

    game_draw_debug_info();
}

void game_draw()
{
    graphics_begin_draw();

    game_draw_board();

    graphics_end_draw();
}
