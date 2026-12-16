// tests/host_stubs.c — the few platform hooks the real game logic (game.c, game_util.c,
// automated_events.c, entity_event.c) calls, so the host suite can run it unchanged.

#include "global.h"

bool g_freeze_cards = false;

void audio_play_sfx(enum SfxId id, float pitch) { (void)id; (void)pitch; }
void audio_set_music_stage(enum MusicStage stage) { (void)stage; }
void game_draw_loading_text(const char *text, uint32_t color, uint32_t back_color) { (void)text; (void)color; (void)back_color; }
void game_draw_offscreen_deck_info() {}
void menu_open_pause() {}
void game_input_update(bool no_input) { (void)no_input; }
bool input_was_button_pressed(unsigned int button) { (void)button; return false; }
void audio_set_save_dialog_active(bool active) { (void)active; }

#ifndef HOST_REAL_SAVE_UTILITY   // tests/test_save_utility.c links the real src/save_utility.c instead
bool save_utility_load_profile(struct Profile *profile)
{
    return profile_load(profile, PROFILE_FILE_NAME);
}

int save_utility_get_slot(void) { return 0; }
bool save_utility_set_slot(int slot) { (void)slot; return false; }
bool save_utility_slot_info(int slot, struct SaveSlotInfo *info)
{
    (void)slot;
    if (info != NULL) memset(info, 0, sizeof(*info));
    return info != NULL;
}

bool save_utility_save_profile(const struct Profile *profile)
{
    return profile_save(profile, PROFILE_FILE_NAME);
}

bool save_utility_save_run(const struct GameState *state, const struct Profile *profile)
{
    (void)profile;
    return save_game_state_to_file(state, SAVE_FILE_NAME);
}

bool save_utility_load_run(struct GameState *state)
{
    return save_load_game_state_from_file(state, SAVE_FILE_NAME);
}

bool save_utility_has_run(void)
{
    FILE *f = fopen(SAVE_FILE_NAME, "rb");
    if (f == NULL) return false;
    uint8_t head[12];
    bool ok = fread(head, 1, sizeof(head), f) == sizeof(head) &&
              save_pack_has_valid_run_header(head, sizeof(head));
    fclose(f);
    return ok;
}

void save_utility_delete_run(const struct Profile *profile)
{
    (void)profile;
    remove(SAVE_FILE_NAME);
}

bool save_utility_run_save_dialog(const struct GameState *state, const struct Profile *profile)
{
    return save_utility_save_run(state, profile);
}

bool save_utility_run_load_dialog(struct GameState *state, struct Profile *profile)
{
    (void)profile;
    return save_utility_load_run(state);
}
#endif
