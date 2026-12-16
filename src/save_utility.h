#pragma once

// save_utility.h — native PSP savedata bridge (sceUtilitySavedata) with file fallback
// and lossless one-time migration from legacy save.dat / profile.dat.
//
// Platform-free header so src/global.h stays includable by the host test suite.

#include <stdbool.h>
#include <stdint.h>

#include "core/profile.h"
#include "core/state.h"

// Silent native autosave / autoload API used by game.c checkpoints, Continue, and profile.
bool save_utility_load_profile(struct Profile *profile);
bool save_utility_save_profile(const struct Profile *profile);
bool save_utility_save_run(const struct GameState *state, const struct Profile *profile);
bool save_utility_load_run(struct GameState *state);
bool save_utility_has_run(void);
void save_utility_delete_run(const struct Profile *profile);

// Profile slots P1..P3 (SAVEPACK_SLOT_COUNT). Every call above acts on the active slot; the choice is
// remembered across launches. Switching drops the old slot's caches and loads the new slot's profile.
struct SaveSlotInfo
{
    bool used;          // the slot holds a profile or a run
    bool has_run;       // a run checkpoint is stored
    uint32_t runs, wins, best_ante;
};

int save_utility_get_slot(void);
bool save_utility_set_slot(int slot);     // false: unchanged (same slot, or out of range)
bool save_utility_slot_info(int slot, struct SaveSlotInfo *info);

// Interactive PSP savedata slot dialogs (LISTSAVE / LISTLOAD) matching Luxotick's fork.
bool save_utility_run_save_dialog(const struct GameState *state, const struct Profile *profile);
bool save_utility_run_load_dialog(struct GameState *state, struct Profile *profile);
