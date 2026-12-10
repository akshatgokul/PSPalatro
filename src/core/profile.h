#pragma once

// core/profile.h — cumulative stats kept in profile.dat across runs.
// Same container as save.dat: magic + version + payload + FNV-1a checksum.

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define PROFILE_VERSION 1
#define PROFILE_FILE_SIZE (8 + 4 + 16 + 4)

struct Profile
{
    uint32_t runs;
    uint32_t wins;
    uint32_t best_ante;
    uint32_t stake_unlocked;    // highest stake a run may start on without Unlock All
};

void profile_init(struct Profile *profile);

// Count a finished run. A win on stake N unlocks N+1 (up to the last stake).
void profile_record_run(struct Profile *profile, bool won, int ante, int stake);

// Record the ante reached by a run that was already counted (Endless Mode after a win).
void profile_note_ante(struct Profile *profile, int ante);

bool profile_serialize(const struct Profile *profile, uint8_t *buffer, size_t buffer_size);
bool profile_deserialize(struct Profile *profile, const uint8_t *buffer, size_t buffer_size);

// A missing or invalid file leaves `profile` freshly initialised and returns false.
bool profile_save(const struct Profile *profile, const char *path);
bool profile_load(struct Profile *profile, const char *path);
