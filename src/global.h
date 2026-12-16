#pragma once

#include <stdint.h>
#include <stdarg.h>

#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspaudiolib.h>
#include <pspaudio.h>
#include <pspdebug.h>
#include <stdlib.h>
#include <pspctrl.h>
#include <psppower.h>
#include <pspgu.h>
#include <pspgum.h>
#include <psprtc.h>
#include <memory.h>
#include <malloc.h>

// Portable game types (no platform headers) — also used by the host test suite
#include "core/state.h"
// Portable core modules
#include "core/rng.h"
#include "core/hands.h"
#include "core/format.h"
#include "core/shop.h"
#include "core/cashout.h"
#include "core/scoring.h"
#include "core/save.h"
#include "core/save_pack.h"
#include "core/vouchers.h"
#include "core/tags.h"
#include "core/decks.h"
#include "core/challenges.h"
#include "core/stakes.h"
#include "core/flow.h"
#include "core/profile.h"
#include "save_utility.h"
#include "audio.h"
#include "menu.h"

#ifdef DEBUG
#define DEBUG_PRINTF(...) printf(__VA_ARGS__)
#else
#define DEBUG_PRINTF(...) ((void)0)
#endif

#define SCREEN_WIDTH    480
#define SCREEN_HEIGHT   272

#define BUFFER_WIDTH    512
#define BUFFER_HEIGHT   272

extern uint32_t g_game_counter;

// GAME UTIL

int game_util_get_joker_type(int index);
int game_util_get_real_joker_type(int index);
void game_util_set_joker_param(int index, int value);
int game_util_get_joker_param(int index);
bool game_util_has_joker_type(int joker_type);
int game_util_get_joker_type_count(int joker_type);
int game_util_get_real_joker_type_count(int joker_type);
bool game_util_is_card_suit(struct Card *card, int suit);
bool game_util_played_hand_contains_pair();
bool game_util_played_hand_contains_three_of_a_kind();
bool game_util_played_hand_contains_four_of_a_kind();
bool game_util_played_hand_contains_two_pair();
bool game_util_played_hand_contains_straight();
bool game_util_played_hand_contains_flush();
bool game_util_played_hand_contains_scoring_face();
char *game_util_get_blind_name(int blind);
double game_util_get_blind_score(int blind);
bool game_util_is_joker_slot_available();
bool game_util_is_consumable_slot_available();
int game_util_get_joker_buy_price(struct Joker *joker);
int game_util_get_joker_sell_price(struct Joker *joker);
int game_util_get_discount_percent();
int game_util_get_booster_price(struct BoosterPack *booster);
int game_util_get_first_shop_single_index();
// int game_util_get_new_shop_joker_type();
int game_util_get_new_joker_type(int excluded_joker_types[], int excluded_joker_types_count, bool only_commons);
int game_util_get_new_tarot_type(int excluded_tarot_types[], int excluded_tarot_types_count);
int game_util_get_new_planet_type(int excluded_planet_types[], int excluded_planet_types_count);
int game_util_get_planet_buy_price(struct Planet *planet);
int game_util_get_planet_sell_price(struct Planet *planet);
int game_util_get_tarot_buy_price(struct Tarot *tarot);
int game_util_get_tarot_sell_price(struct Tarot *tarot);
int game_util_get_reroll_cost();
bool game_util_can_buy(float price);
int game_util_get_default_focus_zone();
void game_util_copy_deck(struct CardReferences *src, struct CardReferences *dst);
void game_util_shuffle_deck(struct CardReferences *deck);
bool game_util_chance_occurs(int num, int den);
int game_util_rand(int min, int max);
int game_util_get_lowest_rank_held_in_hand();
bool game_util_is_card_rank(struct Card *card, int rank);
bool game_util_is_card_face(struct Card *card);
bool game_util_has_scoring_cards_rank(int rank);
void game_init_joker(struct Joker *joker);
void game_init_tarot(struct Tarot *tarot, int type, int edition);
void game_init_planet(struct Planet *planet, int type, int edition);
float game_util_get_item_position(int i, int item_count, float start_x, float width, float item_width);
int game_util_get_first_shop_booster_index();
int game_util_get_first_shop_item_index();
int game_util_get_first_shop_booster_item_index();
double random_double(double min, double max);
float random_float(float min, float max);
int random_int(int min, int max);
void game_util_get_new_booster_pack(int *type, int *size);
void game_util_get_joker_hint_value(struct Joker *joker, char *dst);
void game_util_get_tarot_hint_value(struct Tarot *tarot, char *dst);
bool game_util_can_tarot_be_used(int type);
bool game_util_can_spectral_be_used(int type);
int game_util_get_spectral_sell_price(struct Spectral *spectral);
int game_util_get_spectral_buy_price(struct Spectral *spectral);
int game_util_get_card_buy_price(struct Card *card);
int game_util_get_voucher_buy_price();
int game_util_get_first_shop_voucher_index();
int game_util_get_shop_item_buy_price(int index);
int game_util_get_shop_booster_buy_price(int index);
int game_util_get_new_joker_type_of_rarity(int excluded_joker_types[], int excluded_joker_types_count, int rarity);
struct DrawObject *game_util_get_consumable_draw(struct ConsumableItem *item);
bool game_util_has_room_in_consumables();
bool game_util_has_room_in_jokers();
int game_util_get_card_original_chips(struct Card *card);
int game_util_get_card_chips(struct Card *card);
int game_util_get_planet_type_of_poker_hand(int poker_hand);
int game_util_get_first_scoring_face_card_index();
int game_util_get_index_first_scoring_card();
void game_util_get_first_deck_info_card(int *card_x, int *card_y);
bool game_util_are_cards_same_suit(struct Card *cards[], int card_count);
bool game_util_are_2_cards_same_rank(struct Card *card1, struct Card *card2);
bool game_util_are_cards_rank_consecutive(struct Card *card1, struct Card *card2);
int game_util_get_random_poker_hand();
int game_util_get_hand_size();
int game_util_get_hands();
int game_util_get_discards();
int game_util_get_shop_joker_edition();

// AUTOMATED EVENTS

#define AUTOMATED_EVENT_NONE                0
#define AUTOMATED_EVENT_SCORE               1
#define AUTOMATED_EVENT_DISCARD             2
#define AUTOMATED_EVENT_HAND_CARD_SWAP      3
#define AUTOMATED_EVENT_DRAW                4
#define AUTOMATED_EVENT_CASH_OUT             5
#define AUTOMATED_EVENT_SORT_HAND           6
#define AUTOMATED_EVENT_BUY_JOKER           7
#define AUTOMATED_EVENT_SELL_JOKER          8
#define AUTOMATED_EVENT_BUY_CONSUMABLE      9
#define AUTOMATED_EVENT_SELL_CONSUMABLE     10
#define AUTOMATED_EVENT_USE_PLANET          11
#define AUTOMATED_EVENT_USE_TAROT           12
#define AUTOMATED_EVENT_ADD_SCORE           13
#define AUTOMATED_EVENT_WAIT                14
#define AUTOMATED_EVENT_SELECT_BLIND        15
#define AUTOMATED_EVENT_CEREMONIAL_DAGGER   16
#define AUTOMATED_EVENT_OPEN_BOOSTER        17
#define AUTOMATED_EVENT_ADD_BOOSTER_CARD    18

#define AUTOMATED_EVENT_COUNT               19

void automated_event_set(int event_id, int num_params, ...);
void automated_event_push(int event_id, int num_params, ...);
void automated_event_pop();
void automated_event_clear();
bool automated_event_run();

bool game_is_busy(void);
bool game_reorder_begin(int location, int index);
bool game_reorder_step(int delta);
bool game_reorder_confirm(void);
bool game_reorder_cancel(void);
void game_draw_board(void);

bool game_init_load_file_values();

double game_get_ante_base_score();
double game_get_current_blind_score();
void game_sort_hand_by_rank();
void game_sort_hand();
void game_set_card_hand_positions();
void game_set_card_hand_initial_positions();
void game_set_card_hand_final_positions();
void game_draw_card_into_hand();
void game_discard_card(int i);
void game_set_card_played_hand_final_position();
void game_move_selected_cards_to_played_cards();
void game_set_hand_y(float y);
float game_get_hand_y();
void game_ingame_discard_played_hand();
void game_set_scoring_cards_in_played_hand();

int game_get_card_chips(struct Card *card);
void game_set_card_name(struct Card *card, char *name);

int game_get_selected_poker_hand(struct Card *cards[], int card_count, int scoring_cards[], int *scoring_cards_count);

void game_start_ingame();
void game_go_to_next_blind();
void game_start_ingame();

void game_go_back_to_previous_stage();
void game_go_to_stage(int stage, int sub_stage);

void game_set_initial_final_shop_item_position();
void game_set_initial_final_joker_position();

void game_set_initial_final_consumable_position();

bool game_shop_buy_highlighted_item(bool use_item);

void game_shop_reroll();
void game_sell_joker();

void game_sell_consumable();
bool game_use_consumable();
bool game_use_booster_item();

void game_init_draw_object(struct DrawObject *draw);

void game_set_initial_position(struct DrawObject *draw);

void game_remove_card_from_played_hand(int index);
void game_remove_card_from_full_deck(struct Card *card);
void game_notify_card_destroyed(struct Card *card);   // Caino / Glass Joker growth
void game_notify_cards_added(int count);               // Hologram growth
void game_remove_invalid_cards_full_deck();

struct Card *game_set_new_card();
void game_add_card_to_full_deck(struct Card *card);
void game_add_card_shuffled_to_current_deck(struct Card *card);

void game_remove_joker(int index);

bool game_buy_booster();
bool game_buy_voucher();
bool game_reroll_boss_blind();
bool game_skip_blind();
void game_finish_booster_pack();

void game_set_object_off_screen(struct DrawObject *draw);

void game_discard_selected_cards();

void game_increment_played_poker_hand(int poker_hand);

// Run lifecycle (game.c)
#define SAVE_FILE_NAME      "save.dat"
#define PROFILE_FILE_NAME   "profile.dat"

extern int g_run_info_tab;      // run info tab shown by the draw code: 0 poker hands, 1 blinds, 2 vouchers

struct Profile *game_get_profile();
void game_load_profile();
int game_get_profile_slot();            // active profile slot 0..2 (P1..P3)
bool game_switch_profile(int slot);     // false if the slot is already active (or invalid)
void game_new_run(int deck, int stake, const char *seed);
void game_new_challenge_run(int challenge, const char *seed);   // challenge = index into g_challenges; seed as game_new_run
bool game_continue_run();
bool game_has_save();
bool game_save_checkpoint();
void game_delete_save();
void game_set_run_active(bool active);
int game_autosave_on_exit();     // enum FlowSnapshot: NOW = written, WAIT = retry later, NO = not at a stable stage

void game_add_card_to_hand(struct Card *card);

void game_add_joker(struct Joker *joker);
void game_add_new_joker(int type);
void game_add_random_tarot_consumable();
void game_add_random_spectral_consumable();
void game_level_up_poker_hand(int poker_hand);

// GAME INPUT

void game_input_update(bool no_input);

// DRAW

#define CARD_WIDTH  48
#define CARD_HEIGHT 65

#define BOOSTER_WIDTH  55
#define BOOSTER_HEIGHT 80

#define DRAW_HAND_Y             170.0f
#define DRAW_HAND_Y_IN_SCORE    194.0f
#define DRAW_HAND_Y_IN_BOOSTER  100.0f
#define DRAW_HAND_X             100.0f
#define DRAW_HAND_WIDTH         350.0f
#define DRAW_SELECTED_CARD_Y    140.0f
#define DRAW_PLAYED_CARDS_Y     120.0f
#define DRAW_SCORING_CARDS_Y    110.0f
#define DRAW_JOKERS_X           100.0f
#define DRAW_JOKERS_WIDTH       250.0f
#define DRAW_JOKERS_Y           10.0f
#define DRAW_CONSUMABLES_X      360.0f
#define DRAW_CONSUMABLES_WIDTH  110.0f
#define DRAW_CONSUMABLES_y      10.0f
#define DRAW_DECK_X             420.0f
#define DRAW_DECK_Y             190.0f
#define DRAW_SHOP_SINGLE_X      198.0f
#define DRAW_SHOP_SINGLE_WIDTH  200.0f
#define DRAW_SHOP_SINGLE_Y      100.0f
#define DRAW_SHOP_BOOSTER_X     228.0f
#define DRAW_SHOP_BOOSTER_WIDTH 170.0f
#define DRAW_SHOP_BOOSTER_Y     182.0f
#define DRAW_BOOSTER_ITEMS_X    100.0f
#define DRAW_BOOSTER_ITEMS_Y    180.0f
#define DRAW_BOOSTER_ITEMS_WIDTH 350.0f
#define DRAW_DECK_INFO_WIDTH    400.0f
#define DRAW_DECK_INFO_HEIGHT   250.0f
#define DRAW_RUN_INFO_WIDTH     312.0f
#define DRAW_RUN_INFO_HEIGHT    250.0f

#define CARD_HINT_WIDTH             146.0f
#define CARD_HINT_MIN_HEIGHT        30.0f

float lerp(float min, float max, float t);

void game_init_logic();
void game_update();
void game_draw();

bool game_init_draw();
void game_init_draw_load_fonts();
void game_draw_clear_loading(uint32_t color);
void game_draw_loading_text(const char *text, uint32_t color, uint32_t back_color);
void game_draw_offscreen_deck_info();
int graphics_load_scaled_font(int font, int scale);
void game_draw_card(struct Card *card, struct DrawObject *draw_override);

#define EVENT_MOVE_CARD             0
#define EVENT_ARRANGE_CARDS          1
#define EVENT_POP_UP_CARD            2
#define EVENT_SHOW_NUMBER            3
#define EVENT_SHAKE                  4
#define EVENT_INTERPOLATE_VALUE      5
#define EVENT_POP                    6

#define EVENT_TYPE_COUNT             7

#define EVENT_CARD_LOCATION_HAND          1
#define EVENT_CARD_LOCATION_PLAYED        2
#define EVENT_CARD_LOCATION_JOKER         3
#define EVENT_CARD_LOCATION_CONSUMABLES   4
#define EVENT_CARD_LOCATION_SHOP_SINGLES  5
#define EVENT_CARD_LOCATION_BOOSTER_ITEMS 6

struct Position
{
    float x, y;
};

void event_init();
void event_run();
void event_reset_score_sounds();
int event_add(int type, int sub_type, int card_location, int card_index, float position_x, float position_y, int duration);
int event_add_show_number(double number, int card_index, int card_location, int number_type, int duration);
int event_add_show_number_joker(double number, int joker_index, int number_type, int duration);
int event_add_show_text(int card_index, int card_location, int text_type, const char *text, int duration);
int event_add_show_text_joker(int joker_index, int text_type, const char *text, int duration);
void event_clear_popups(void);
int event_popup_queue_count(void);
void popup_layout_boxes(float *x, float *y, const float *w, const float *h, int count,
                        float min_x, float max_x, float min_y, float max_y, float gap);
void game_draw_score_number();
int event_add_shake_joker(int joker_index, int duration);
int event_add_shake_item(struct DrawObject *draw, int duration);
int event_add_pop_joker(int joker_index, int duration);
int event_add_pop_item(struct DrawObject *draw, int duration);
int event_add_interpolate_value(float *value, float start_y, float end_y, int duration);

// AUDIO

void audio_init();
void audio_end();
void audio_update();
void audio_stop();
void audio_set_save_dialog_active(bool active);


// GRAPHICS

#define GRAPHICS_TEXTURE_FILTER_NEAREST     GU_NEAREST
#define GRAPHICS_TEXTURE_FILTER_LINEAR      GU_LINEAR

struct Image
{
    uint8_t *data;
    int w, h, channels;
};

#define COLOR_WHITE         0xFFFFFFFF
#define COLOR_BLACK         0xFF000000
#define COLOR_TEAL          0xFF808000
#define COLOR_RED           0xFF0000FF
#define COLOR_GREEN         0xFF00FF00
#define COLOR_BLUE          0xFFFF0000
#define COLOR_LIGHT_GREY    0xFF888888
#define COLOR_LIGHT_GREY_2  0xFFC0C0C0
#define COLOR_DARK_GREY     0xFF3C3A2E // 0xFF444237
#define COLOR_DARK_GREY_2   0xFF252317
#define COLOR_LIGHT_BLUE    0xFFFF9D00
#define COLOR_LIGHT_RED     0xFF555FFE
#define COLOR_LIGHT_BLUE_2  0xFFFF4040
#define COLOR_LIGHT_RED_2   0xFF4040FF
#define COLOR_YELLOW        0xFF49B3EF
#define COLOR_SHADOW        0x3C000000

#define COLOR_BACKGROUND    0xFF608000

#define COLOR_TEXT_RED      COLOR_LIGHT_RED
#define COLOR_TEXT_BLUE     COLOR_LIGHT_BLUE
#define COLOR_TEXT_GREEN    0xFF86BD35
#define COLOR_TEXT_ORANGE   0xFF0098FF
#define COLOR_TEXT_PURPLE   0xFF9C557B
#define COLOR_TEXT_CYAN     COLOR_LIGHT_BLUE
#define COLOR_TEXT_YELLOW   COLOR_YELLOW

#define COLOR_RED_BUTTON    COLOR_LIGHT_RED
#define COLOR_GREEN_BUTTON  COLOR_TEXT_GREEN

#define COLOR_SCORE_NUMBER_TEXT_CHIPS       COLOR_LIGHT_BLUE
#define COLOR_SCORE_NUMBER_TEXT_ADD_MULT    COLOR_LIGHT_RED
#define COLOR_SCORE_NUMBER_TEXT_MULT_MULT   COLOR_LIGHT_RED
#define COLOR_SCORE_NUMBER_TEXT_MONEY       0xFF58B9F3

// Extended text-popup badge types (extend SCORE_NUMBER_*)
#define SCORE_NUMBER_TEXT_FILTER    10
#define SCORE_NUMBER_TEXT_TAROT     11
#define SCORE_NUMBER_TEXT_PLANET    12
#define SCORE_NUMBER_TEXT_SPECTRAL  13
#define SCORE_NUMBER_TEXT_RED       14
#define SCORE_NUMBER_TEXT_MONEY     15
#define SCORE_NUMBER_TEXT_BLUE      16

void graphics_init();

void setup_callbacks();
int running();
void callbacks_request_save();      // exit / suspend callbacks raise it; the main loop serves it (main.c)
int callbacks_save_requested();
void callbacks_save_finished();
int graphics_load_small_font();
int graphics_load_big_font();
struct Image graphics_load_image_from_archive(const char *filename);
struct Image graphics_load_image(const char *filename);
void graphics_destroy_image(struct Image *image);
int graphics_load_texture_from_image(struct Image *loaded_image, int start_x, int start_y);
int graphics_load_texture_from_image_16bit(struct Image *loaded_image, int start_x, int start_y);
int graphics_load_texture_from_archive(const char *filename, int start_x, int start_y);
int graphics_load_texture_from_archive_16bit(const char *filename, int start_x, int start_y);
int graphics_load_texture(const char *filename, int start_x, int start_y);
int graphics_load_texture_16bit(const char *filename, int start_x, int start_y);
void graphics_destroy_texture(int texture);
int graphics_load_font(const char *filename, int width, int height, int length_x, int length_y);
void graphics_destroy_font(int font);
void graphics_begin_draw();
void graphics_end_draw();
void graphics_clear(uint32_t color);
void graphics_set_no_texture();
void graphics_set_texture(int texture, int filter);
void graphics_draw_rotated_quad(float x, float y, float w, float h, int16_t u, int16_t v, int16_t uw, int16_t vh, uint32_t color, float angle);
void graphics_draw_quad(float x, float y, float w, float h, int16_t u, int16_t v, int16_t uw, int16_t vh, uint32_t color);
void graphics_draw_solid_quad(float x, float y, float w, float h, uint32_t color);
void graphics_draw_text_center(int font, const char *text, float x, float y, float size, uint32_t color);
void graphics_draw_text(int font, const char *text, float x, float y, float size, uint32_t color);
void graphics_draw_text_formatted_center(int font, const char *text, void *item, float x, float y, float size, uint32_t color);
void graphics_draw_text_formatted(int font, const char *text, void *item, float x, float y, float size, uint32_t color);
void graphics_clear_loading_text(uint32_t clear_color);
void graphics_show_loading_text(int font_tex, const char *text, float x, float y, float size, uint32_t text_color, bool clear, uint32_t clear_color);
void graphics_set_offscreen_render_target();
void graphics_unset_offscreen_render_target();
void graphics_flush_quads();
int graphics_load_ttf_font_from_archive(const char *filename, float pixel_height, bool shadow);
float graphics_get_text_width(int font, const char *text);
float graphics_get_formatted_text_width(int font, const char *text, void *item);

extern bool g_freeze_cards;

#define INPUT_BUTTON_LEFT           PSP_CTRL_LEFT
#define INPUT_BUTTON_RIGHT          PSP_CTRL_RIGHT
#define INPUT_BUTTON_UP             PSP_CTRL_UP
#define INPUT_BUTTON_DOWN           PSP_CTRL_DOWN
#define INPUT_BUTTON_CROSS          PSP_CTRL_CROSS
#define INPUT_BUTTON_CIRCLE         PSP_CTRL_CIRCLE
#define INPUT_BUTTON_SQUARE         PSP_CTRL_SQUARE
#define INPUT_BUTTON_TRIANGLE       PSP_CTRL_TRIANGLE
#define INPUT_BUTTON_START          PSP_CTRL_START
#define INPUT_BUTTON_LEFT_TRIGGER   PSP_CTRL_LTRIGGER
#define INPUT_BUTTON_RIGHT_TRIGGER  PSP_CTRL_RTRIGGER

// INPUT

void input_init();
void input_update();
bool input_is_button_down(unsigned int button);
bool input_was_button_pressed(unsigned int button);
bool input_was_button_released(unsigned int button);

// ARCHIVE

bool archive_open(const char *filename);
void archive_close();
uint8_t *archive_load_file_entry(const char *filename, size_t *file_size);
size_t archive_get_file_entry_size(const char *filename);

// INI

enum IniTokenType {
    INI_TOKEN_SECTION,
    INI_TOKEN_KEY,
    INI_TOKEN_VALUE,
    INI_TOKEN_COMMENT,
    INI_TOKEN_EOF,
    INI_TOKEN_ERROR
};

bool ini_open(const char *filename);
void ini_close();
enum IniTokenType ini_read_token(char *buffer, int buffer_size);

// Game Constants

#define GAME_CHANCE_COMMON_JOKER        70  // 70%
#define GAME_CHANCE_UNCOMMON_JOKER      25  // 25%
#define GAME_CHANCE_RARE_JOKER           5  //  5%
