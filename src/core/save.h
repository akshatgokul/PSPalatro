#pragma once

// core/save.h — versioned binary serialization of the run state.
//
// Layout: magic(8) + version(u32) + payload + fnv1a checksum(u32 over payload).
// Decks are stored as indexes into all_cards so loads are pointer-safe.
// Version bump = incompatible; older/newer versions are refused.

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "state.h"
#include "rng.h"

#define SAVE_VERSION 1

// Size of the buffer save_serialize needs for this state.
size_t save_serialized_size(const struct GameState *state);

// Serialize/deserialize in memory (round-trippable, host-testable).
bool save_serialize(const struct GameState *state, uint8_t *buffer, size_t buffer_size);
bool save_deserialize(struct GameState *state, const uint8_t *buffer, size_t buffer_size);

// File convenience wrappers (portable stdio; the PSP build points them at
// the Memory Stick, the host tests at temp files).
bool save_game_state_to_file(const struct GameState *state, const char *path);
bool save_load_game_state_from_file(struct GameState *state, const char *path);
