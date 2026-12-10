#pragma once

// core/save.h — versioned binary serialization of the run state.
//
// Layout: magic(8) + version(u32) + payload + fnv1a checksum(u32 over payload).
// Decks are stored as indexes into all_cards so loads are pointer-safe.
// v7 = the v6 payload followed by an extension block (queued tag packs and, for a "live" snapshot, the
// in-round / shop state). The reader accepts v6 (converted: extension defaults) and v7; any other version
// is refused with SAVE_RESULT_UNKNOWN_VERSION so the caller can keep the file.

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "state.h"
#include "rng.h"

#define SAVE_VERSION 7
#define SAVE_VERSION_MIN 6

bool save_version_readable(uint32_t version);

// Why the last save_deserialize call failed (NONE before the first call or after save_clear_last_result).
enum SaveResult
{
    SAVE_RESULT_NONE,
    SAVE_RESULT_OK,
    SAVE_RESULT_CORRUPT,            // bad magic/checksum/size/field: the data is unusable
    SAVE_RESULT_UNKNOWN_VERSION     // intact header from another format version: keep the file
};

enum SaveResult save_last_result(void);
void save_clear_last_result(void);

// FNV-1a over a byte range (also used by profile.dat).
uint32_t save_checksum(const uint8_t *data, size_t len);

// Size of the buffer save_serialize needs for this state.
size_t save_serialized_size(const struct GameState *state);

// Serialize/deserialize in memory (round-trippable, host-testable).
bool save_serialize(const struct GameState *state, uint8_t *buffer, size_t buffer_size);
bool save_deserialize(struct GameState *state, const uint8_t *buffer, size_t buffer_size);

// File convenience wrappers (portable stdio; the PSP build points them at
// the Memory Stick, the host tests at temp files).
bool save_game_state_to_file(const struct GameState *state, const char *path);
bool save_load_game_state_from_file(struct GameState *state, const char *path);
