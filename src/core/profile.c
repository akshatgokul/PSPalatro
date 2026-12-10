#include "profile.h"

#include <stdio.h>
#include <string.h>

#include "save.h"
#include "state.h"

static const char PROFILE_MAGIC[8] = { 'P', 'S', 'P', 'L', 'P', 'R', 'O', 'F' };

void profile_init(struct Profile *profile)
{
    memset(profile, 0, sizeof(*profile));
}

void profile_note_ante(struct Profile *profile, int ante)
{
    if (ante > 0 && (uint32_t)ante > profile->best_ante) profile->best_ante = (uint32_t)ante;
}

void profile_record_run(struct Profile *profile, bool won, int ante, int stake)
{
    profile->runs++;
    profile_note_ante(profile, ante);
    if (won)
    {
        profile->wins++;
        uint32_t next = (uint32_t)MIN(MAX(stake, 0) + 1, STAKE_COUNT - 1);
        if (next > profile->stake_unlocked) profile->stake_unlocked = next;
    }
}

static void put32(uint8_t *dst, uint32_t v)
{
    for (int i = 0; i < 4; i++) dst[i] = (uint8_t)(v >> (8 * i));
}

static uint32_t get32(const uint8_t *src)
{
    return (uint32_t)src[0] | ((uint32_t)src[1] << 8) | ((uint32_t)src[2] << 16) | ((uint32_t)src[3] << 24);
}

bool profile_serialize(const struct Profile *profile, uint8_t *buffer, size_t buffer_size)
{
    if (buffer_size < PROFILE_FILE_SIZE) return false;
    memcpy(buffer, PROFILE_MAGIC, 8);
    put32(buffer + 8, PROFILE_VERSION);
    put32(buffer + 12, profile->runs);
    put32(buffer + 16, profile->wins);
    put32(buffer + 20, profile->best_ante);
    put32(buffer + 24, profile->stake_unlocked);
    put32(buffer + 28, save_checksum(buffer + 12, 16));
    return true;
}

bool profile_deserialize(struct Profile *profile, const uint8_t *buffer, size_t buffer_size)
{
    if (buffer_size != PROFILE_FILE_SIZE) return false;
    if (memcmp(buffer, PROFILE_MAGIC, 8) != 0) return false;
    if (get32(buffer + 8) != PROFILE_VERSION) return false;
    if (get32(buffer + 28) != save_checksum(buffer + 12, 16)) return false;
    uint32_t stake_unlocked = get32(buffer + 24);
    if (stake_unlocked >= STAKE_COUNT) return false;

    profile->runs = get32(buffer + 12);
    profile->wins = get32(buffer + 16);
    profile->best_ante = get32(buffer + 20);
    profile->stake_unlocked = stake_unlocked;
    return true;
}

bool profile_save(const struct Profile *profile, const char *path)
{
    uint8_t buffer[PROFILE_FILE_SIZE];
    if (!profile_serialize(profile, buffer, sizeof(buffer))) return false;

    FILE *f = fopen(path, "wb");
    if (f == NULL) return false;
    bool ok = fwrite(buffer, 1, sizeof(buffer), f) == sizeof(buffer);
    if (fclose(f) != 0) ok = false;
    return ok;
}

bool profile_load(struct Profile *profile, const char *path)
{
    profile_init(profile);

    FILE *f = fopen(path, "rb");
    if (f == NULL) return false;
    uint8_t buffer[PROFILE_FILE_SIZE + 1];
    size_t n = fread(buffer, 1, sizeof(buffer), f);   // one extra byte: a longer file is invalid
    fclose(f);

    struct Profile loaded;
    if (!profile_deserialize(&loaded, buffer, n)) return false;
    *profile = loaded;
    return true;
}
