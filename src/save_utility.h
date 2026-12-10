#pragma once

// save_utility.h — native PSP savedata bridge (sceUtilitySavedata) with file fallback
// and lossless one-time migration from legacy save.dat / profile.dat.
//
// Platform-free header so src/global.h stays includable by the host test suite.

#include <stdbool.h>

#include "core/profile.h"
#include "core/state.h"

// Silent native autosave / autoload API used by game.c checkpoints, Continue, and profile.
bool save_utility_load_profile(struct Profile *profile);
bool save_utility_save_profile(const struct Profile *profile);
bool save_utility_save_run(const struct GameState *state, const struct Profile *profile);
bool save_utility_load_run(struct GameState *state);
bool save_utility_has_run(void);
void save_utility_delete_run(const struct Profile *profile);

// Interactive PSP savedata slot dialogs (LISTSAVE / LISTLOAD) matching Luxotick's fork.
bool save_utility_run_save_dialog(const struct GameState *state, const struct Profile *profile);
bool save_utility_run_load_dialog(struct GameState *state, struct Profile *profile);
