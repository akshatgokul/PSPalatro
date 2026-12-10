#include "global.h"
#include "draw_ui.h"

#define ROUND_TEX_SIZE  16
#define SWIRL_SIZE      256
#define SWIRL_SPAN      720.0f  // screen px covered by a swirl layer (covers the screen at any rotation)
#define SWIRL_LEVELS    3       // contrast 1, 2, 3
#define VIGNETTE_SIZE   64
#define DEBUFF_SIZE     64

static int tex_round = -1;
static int tex_vignette = -1;
static int tex_debuff = -1;
static int tex_swirl[SWIRL_LEVELS][2];

static uint32_t channel(uint32_t c, int shift) { return (c >> shift) & 0xFF; }

static uint32_t pack(float r, float g, float b, uint32_t a)
{
    r = CLAMP(r, 0.0f, 255.0f); g = CLAMP(g, 0.0f, 255.0f); b = CLAMP(b, 0.0f, 255.0f);
    return (a << 24) | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
}

// mix_colours(a, b, t) from the Lua: a*t + b*(1-t)
uint32_t ui_mix(uint32_t a, uint32_t b, float t)
{
    return pack(channel(a, 0) * t + channel(b, 0) * (1.0f - t),
                channel(a, 8) * t + channel(b, 8) * (1.0f - t),
                channel(a, 16) * t + channel(b, 16) * (1.0f - t), channel(a, 24));
}

uint32_t ui_scale(uint32_t c, float f)
{
    return pack(channel(c, 0) * f, channel(c, 8) * f, channel(c, 16) * f, channel(c, 24));
}

uint32_t ui_darken(uint32_t c, float t) { return ui_scale(c, 1.0f - t); }
uint32_t ui_lighten(uint32_t c, float t) { return ui_mix(c, UI_WHITE, 1.0f - t); }

static int texture_from_rgba(uint32_t *pixels, int w, int h)
{
    struct Image image = { (uint8_t *)pixels, w, h, 4 };
    int tex = graphics_load_texture_from_image_16bit(&image, 0, 0);
    free(pixels);
    return tex;
}

// White disc with 4x4 supersampled coverage alpha: the corners of every rounded rect.
static int make_round_texture()
{
    uint32_t *px = malloc(ROUND_TEX_SIZE * ROUND_TEX_SIZE * 4);
    if (!px) return -1;
    float r = ROUND_TEX_SIZE / 2.0f;
    for (int y = 0; y < ROUND_TEX_SIZE; y++)
    {
        for (int x = 0; x < ROUND_TEX_SIZE; x++)
        {
            int inside = 0;
            for (int sy = 0; sy < 4; sy++)
                for (int sx = 0; sx < 4; sx++)
                {
                    float dx = x + (sx + 0.5f) / 4.0f - r, dy = y + (sy + 0.5f) / 4.0f - r;
                    if (dx * dx + dy * dy <= r * r) inside++;
                }
            px[y * ROUND_TEX_SIZE + x] = ((uint32_t)(inside * 255 / 16) << 24) | 0xFFFFFF;
        }
    }
    return texture_from_rgba(px, ROUND_TEX_SIZE, ROUND_TEX_SIZE);
}

static int make_vignette_texture()
{
    uint32_t *px = malloc(VIGNETTE_SIZE * VIGNETTE_SIZE * 4);
    if (!px) return -1;
    for (int y = 0; y < VIGNETTE_SIZE; y++)
    {
        for (int x = 0; x < VIGNETTE_SIZE; x++)
        {
            float nx = (x + 0.5f) / VIGNETTE_SIZE * 2.0f - 1.0f, ny = (y + 0.5f) / VIGNETTE_SIZE * 2.0f - 1.0f;
            float d = sqrtf(nx * nx + ny * ny) / 1.41421356f;
            float a = CLAMP((d - 0.45f) / 0.55f, 0.0f, 1.0f);
            px[y * VIGNETTE_SIZE + x] = ((uint32_t)(a * a * 150.0f) << 24);
        }
    }
    return texture_from_rgba(px, VIGNETTE_SIZE, VIGNETTE_SIZE);
}

// debuff.fs: the red X is the band |u+v-1| < 0.1 and its mirror, in the sprite's own uv space,
// so one texture stretched over any card/joker quad matches the shader. 4x4 supersampled edges.
static int make_debuff_texture()
{
    uint32_t *px = malloc(DEBUFF_SIZE * DEBUFF_SIZE * 4);
    if (!px) return -1;
    for (int y = 0; y < DEBUFF_SIZE; y++)
    {
        for (int x = 0; x < DEBUFF_SIZE; x++)
        {
            int inside = 0;
            for (int sy = 0; sy < 4; sy++)
                for (int sx = 0; sx < 4; sx++)
                {
                    float u = (x + (sx + 0.5f) / 4.0f) / DEBUFF_SIZE, v = (y + (sy + 0.5f) / 4.0f) / DEBUFF_SIZE;
                    if (fabsf(u + v - 1.0f) < 0.1f || fabsf(v - u) < 0.1f) inside++;
                }
            px[y * DEBUFF_SIZE + x] = ((uint32_t)(inside * 255 / 16) << 24) | (UI_RED & 0xFFFFFF);
        }
    }
    return texture_from_rgba(px, DEBUFF_SIZE, DEBUFF_SIZE);
}

// resources/shaders/background.fs evaluated once (time 0, spin_amount 0) over a SWIRL_SPAN square
// centred on the swirl centre; returns the raw paint amount length(uv)*0.035 per texel.
static float *make_swirl_paint()
{
    float *paint = malloc(SWIRL_SIZE * SWIRL_SIZE * sizeof(float));
    if (!paint) return NULL;
    const float diag = sqrtf(SCREEN_WIDTH * SCREEN_WIDTH + SCREEN_HEIGHT * SCREEN_HEIGHT);
    const float angle = 302.2f - 10.0f;
    const float ca = cosf(angle), sa = sinf(angle);
    for (int j = 0; j < SWIRL_SIZE; j++)
    {
        for (int i = 0; i < SWIRL_SIZE; i++)
        {
            float dx = ((i + 0.5f) / SWIRL_SIZE - 0.5f) * SWIRL_SPAN / diag;
            float dy = ((j + 0.5f) / SWIRL_SIZE - 0.5f) * SWIRL_SPAN / diag;
            float ux = (dx * ca - dy * sa) * 30.0f, uy = (dx * sa + dy * ca) * 30.0f;
            float u2x = ux + uy, u2y = ux + uy;
            for (int k = 0; k < 5; k++)
            {
                float m = sinf(ux > uy ? ux : uy);
                u2x += m + ux;
                u2y += m + uy;
                ux += 0.5f * cosf(5.1123314f + 0.353f * u2y);
                uy += 0.5f * sinf(u2x);
                float t = cosf(ux + uy) - sinf(ux * 0.711f - uy);
                ux -= t;
                uy -= t;
            }
            paint[j * SWIRL_SIZE + i] = sqrtf(ux * ux + uy * uy) * 0.035f;
        }
    }
    return paint;
}

static const uint8_t bayer4[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };

// The shader output is a convex mix w1*c1 + w2*c2 + w3*c3. Drawn as clear(c3), then c1 at
// alpha a1, then c2 at alpha a2: a2 = w2, a1 = w1 / (w1 + w3). Alphas are Bayer-dithered
// to 4 bits so the 4444 texture does not band once bilinear-magnified.
static bool make_swirl_level(const float *paint, float contrast, int *tex_out)
{
    uint32_t *layer1 = malloc(SWIRL_SIZE * SWIRL_SIZE * 4);
    uint32_t *layer2 = malloc(SWIRL_SIZE * SWIRL_SIZE * 4);
    if (!layer1 || !layer2) { free(layer1); free(layer2); return false; }
    float cm = 0.25f * contrast + 1.2f;
    float k = 0.3f / contrast;
    for (int j = 0; j < SWIRL_SIZE; j++)
    {
        for (int i = 0; i < SWIRL_SIZE; i++)
        {
            float p = CLAMP(paint[j * SWIRL_SIZE + i] * cm, 0.0f, 2.0f);
            float c1p = fmaxf(0.0f, 1.0f - cm * fabsf(1.0f - p));
            float c2p = fmaxf(0.0f, 1.0f - cm * fabsf(p));
            float c3p = 1.0f - fminf(1.0f, c1p + c2p);
            float w1 = k + (1.0f - k) * c1p, w2 = (1.0f - k) * c2p, w3 = (1.0f - k) * c3p;
            float sum = w1 + w2 + w3;
            float a2 = w2 / sum;
            float a1 = (w1 + w3) > 0.0f ? w1 / (w1 + w3) : 0.0f;
            float d = bayer4[(j & 3) * 4 + (i & 3)] / 16.0f;
            uint32_t q1 = (uint32_t)CLAMP(a1 * 15.0f + d, 0.0f, 15.0f);
            uint32_t q2 = (uint32_t)CLAMP(a2 * 15.0f + d, 0.0f, 15.0f);
            layer1[j * SWIRL_SIZE + i] = ((q1 * 17) << 24) | 0xFFFFFF;
            layer2[j * SWIRL_SIZE + i] = ((q2 * 17) << 24) | 0xFFFFFF;
        }
    }
    tex_out[0] = texture_from_rgba(layer1, SWIRL_SIZE, SWIRL_SIZE);
    tex_out[1] = texture_from_rgba(layer2, SWIRL_SIZE, SWIRL_SIZE);
    return tex_out[0] >= 0 && tex_out[1] >= 0;
}

bool draw_ui_init()
{
    game_draw_loading_text("Building UI textures", COLOR_WHITE, COLOR_BLACK);
    if ((tex_round = make_round_texture()) < 0) return false;
    if ((tex_vignette = make_vignette_texture()) < 0) return false;
    if ((tex_debuff = make_debuff_texture()) < 0) return false;

    game_draw_loading_text("Building background", COLOR_WHITE, COLOR_BLACK);
    float *paint = make_swirl_paint();
    if (!paint) return false;
    bool ok = true;
    for (int level = 0; level < SWIRL_LEVELS && ok; level++)
    {
        ok = make_swirl_level(paint, level + 1.0f, tex_swirl[level]);
    }
    free(paint);
    return ok;
}

// 9-slice from the disc texture: 4 corner sprites + 3 fill sprites, one texture bind.
void draw_ui_rect(float x, float y, float w, float h, float r, uint32_t color)
{
    if (r * 2.0f > w) r = w / 2.0f;
    if (r * 2.0f > h) r = h / 2.0f;
    const int q = ROUND_TEX_SIZE / 2;
    graphics_set_texture(tex_round, GRAPHICS_TEXTURE_FILTER_LINEAR);
    graphics_draw_quad(x, y, r, r, 0, 0, q, q, color);
    graphics_draw_quad(x + w - r, y, r, r, q, 0, q, q, color);
    graphics_draw_quad(x, y + h - r, r, r, 0, q, q, q, color);
    graphics_draw_quad(x + w - r, y + h - r, r, r, q, q, q, q, color);
    graphics_draw_quad(x + r, y, w - 2.0f * r, h, q - 1, q - 1, 2, 2, color);
    graphics_draw_quad(x, y + r, r, h - 2.0f * r, q - 1, q - 1, 2, 2, color);
    graphics_draw_quad(x + w - r, y + r, r, h - 2.0f * r, q - 1, q - 1, 2, 2, color);
}

// Box with Balatro's "emboss": a darker lip of the same colour under it.
void draw_ui_box(float x, float y, float w, float h, uint32_t color)
{
    draw_ui_rect(x, y + 2.0f, w, h, 3.0f, ui_darken(color, 0.4f));
    draw_ui_rect(x, y, w, h, 3.0f, color);
}

void draw_ui_button(float x, float y, float w, float h, uint32_t color, bool focused)
{
    if (focused) draw_ui_rect(x - 2.0f, y - 2.0f, w + 4.0f, h + 6.0f, 4.0f, UI_WHITE);
    draw_ui_rect(x + 1.0f, y + 3.0f, w, h, 3.0f, UI_SHADOW);
    draw_ui_box(x, y, w, h, color);
}

void draw_ui_debuff_overlay(float x, float y, float w, float h, float angle)
{
    graphics_set_texture(tex_debuff, GRAPHICS_TEXTURE_FILTER_LINEAR);
    graphics_draw_rotated_quad(x, y, w, h, 0, 0, DEBUFF_SIZE, DEBUFF_SIZE, COLOR_WHITE, angle);
}

void draw_ui_background(uint32_t c1, uint32_t c2, uint32_t c3, float contrast, int time)
{
    int level = CLAMP((int)(contrast + 0.5f), 1, SWIRL_LEVELS) - 1;
    graphics_clear(c3);

    // Slow spin + breathing stands in for the shader's per-pixel paint flow.
    float angle = time * 0.0015f;
    float s = SWIRL_SPAN * (1.0f + 0.03f * sinf(time * 0.004f));
    float cx = SCREEN_WIDTH / 2.0f + 0.12f * sqrtf(SCREEN_WIDTH * SCREEN_WIDTH + SCREEN_HEIGHT * SCREEN_HEIGHT);
    float cy = SCREEN_HEIGHT / 2.0f;
    for (int layer = 0; layer < 2; layer++)
    {
        graphics_set_texture(tex_swirl[level][layer], GRAPHICS_TEXTURE_FILTER_LINEAR);
        graphics_draw_rotated_quad(cx - s / 2.0f, cy - s / 2.0f, s, s, 0, 0, SWIRL_SIZE, SWIRL_SIZE, layer == 0 ? c1 : c2, angle);
    }

    graphics_set_texture(tex_vignette, GRAPHICS_TEXTURE_FILTER_LINEAR);
    graphics_draw_quad(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0, 0, VIGNETTE_SIZE, VIGNETTE_SIZE, COLOR_WHITE);
}

#ifdef DEBUG
// Renderer counters of the previous frame; SELECT hides/shows it so screenshots stay clean.
void draw_ui_debug_overlay()
{
    extern SceCtrlData g_pad;
    extern int g_automated_event_stack_pos;
    static bool hidden = false;
    static uint64_t last_us = 0;
    static float frame_us = 16667.0f;

    uint64_t now = sceKernelGetSystemTimeWide();
    if (last_us != 0) frame_us += ((float)(now - last_us) - frame_us) * 0.05f;
    last_us = now;
    if (input_was_button_pressed(PSP_CTRL_SELECT)) hidden = !hidden;
    if (hidden) return;

    const struct GraphicsFrameStats *st = graphics_get_frame_stats();
    char line[3][64];
    snprintf(line[0], sizeof(line[0]), "FPS %.1f upd %.1f drw %.1f max %.1fms", 1e6f / frame_us,
             st->update_us / 1000.0f, st->draw_us / 1000.0f, st->worst_us / 1000.0f);
    snprintf(line[1], sizeof(line[1]), "calls %d vtx %d tex %d gly %d rst %d",
             st->draw_calls, st->vertices, st->binds, st->glyphs, st->restarts);
    snprintf(line[2], sizeof(line[2]), "EV %d PAD %08X aud %d/%d", g_automated_event_stack_pos,
             (unsigned)g_pad.Buttons, g_debug_info.audio_wait_read, g_debug_info.audio_wait_write);
    graphics_draw_solid_quad(0, 0, 272, 42, 0xC0000000);
    for (int i = 0; i < 3; i++) graphics_draw_text(font_small, line[i], 3, 2 + i * 13, 1.0f, COLOR_WHITE);
}
#endif

void draw_ui_button_icon(int icon, float x, float y, float size)
{
    // button_sprite_map columns (UI_definitions.lua) of the 32 px gamepad_ui.png cells
    static const uint8_t cell[UI_ICON_COUNT][2] = {
        { 0, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 }, { 3, 1 }, { 4, 2 }, { 5, 2 },
        { 8, 1 }, { 9, 1 }, { 10, 1 }, { 11, 1 }, { 12, 1 }, { 13, 1 }
    };
    extern int tex_gamepad_ui;  // draw.c
    graphics_set_texture(tex_gamepad_ui, GRAPHICS_TEXTURE_FILTER_LINEAR);
    graphics_draw_quad(floorf(x), floorf(y), size, size, cell[icon][0] * 32, cell[icon][1] * 32, 32, 32, COLOR_WHITE);
}

#define PROMPT_ICON     16.0f
#define PROMPT_LABEL_GAP 2.0f

static float prompt_width(const struct UiPrompt *p)
{
    float w = PROMPT_LABEL_GAP + graphics_get_text_width(font_small, p->label);
    for (int i = 0; i < UI_PROMPT_ICONS && p->icons[i] != UI_ICON_NONE; i++) w += PROMPT_ICON;
    return w;
}

void draw_ui_prompt_bar(const struct UiPrompt *prompts, int count)
{
    float top = SCREEN_HEIGHT - UI_PROMPT_BAR_H;
    float total = 0.0f;
    for (int i = 0; i < count; i++) total += prompt_width(&prompts[i]);
    float gap = count > 1 ? CLAMP((SCREEN_WIDTH - 16.0f - total) / (count - 1), 4.0f, 14.0f) : 0.0f;
    float x = floorf((SCREEN_WIDTH - total - gap * (count - 1)) / 2.0f);
    float cy = top + UI_PROMPT_BAR_H / 2.0f;

    graphics_draw_solid_quad(0.0f, top, SCREEN_WIDTH, UI_PROMPT_BAR_H, (UI_BLACK & 0xFFFFFF) | 0xE0000000);
    graphics_draw_solid_quad(0.0f, top, SCREEN_WIDTH, 1.0f, UI_L_BLACK);
    for (int i = 0; i < count; i++)
    {
        const struct UiPrompt *p = &prompts[i];
        for (int k = 0; k < UI_PROMPT_ICONS && p->icons[k] != UI_ICON_NONE; k++)
        {
            draw_ui_button_icon(p->icons[k], x, cy - PROMPT_ICON / 2.0f, PROMPT_ICON);
            x += PROMPT_ICON;
        }
        x += PROMPT_LABEL_GAP;
        float w = graphics_get_text_width(font_small, p->label);
        graphics_draw_text_center(font_small, p->label, x + w / 2.0f, cy, 1.0f, COLOR_WHITE);
        x += w + gap;
    }
}
