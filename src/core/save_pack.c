#include "save_pack.h"

#include <stdio.h>
#include <string.h>

#include "profile.h"
#include "save.h"

static const char SAVEPACK_MAGIC[8] = { 'P', 'S', 'P', 'L', 'P', 'A', 'C', 'K' };
static const char RUN_SAVE_MAGIC[8] = { 'P', 'S', 'P', 'L', 'A', 'T', 'R', 'O' };

static void put_u32(uint8_t *dst, uint32_t v)
{
    dst[0] = (uint8_t)(v & 0xFFu);
    dst[1] = (uint8_t)((v >> 8) & 0xFFu);
    dst[2] = (uint8_t)((v >> 16) & 0xFFu);
    dst[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint32_t get_u32(const uint8_t *src)
{
    return (uint32_t)src[0] |
           ((uint32_t)src[1] << 8) |
           ((uint32_t)src[2] << 16) |
           ((uint32_t)src[3] << 24);
}

size_t save_pack_size(size_t profile_len, size_t run_len)
{
    return (size_t)SAVEPACK_HEADER_SIZE + profile_len + run_len + (size_t)SAVEPACK_TRAILER_SIZE;
}

size_t save_pack_aligned_size(size_t payload_size)
{
    if (payload_size == 0) return 64u;
    return (payload_size + 63u) & ~(size_t)63u;
}

bool save_pack_encode(bool has_profile, const uint8_t *profile_data, size_t profile_len,
                      bool has_run, const uint8_t *run_data, size_t run_len,
                      uint8_t *out_buf, size_t out_cap, size_t *out_written)
{
    if (out_buf == NULL) return false;
    if (has_profile && (profile_data == NULL || profile_len != PROFILE_FILE_SIZE)) return false;
    if (!has_profile && profile_len != 0) return false;
    if (has_run && (run_data == NULL || run_len == 0 || run_len > SAVEPACK_MAX_RUN_SIZE)) return false;
    if (!has_run && run_len != 0) return false;

    size_t total = save_pack_size(profile_len, run_len);
    if (out_cap < total) return false;

    uint32_t flags = 0;
    if (has_profile) flags |= SAVEPACK_FLAG_HAS_PROFILE;
    if (has_run) flags |= SAVEPACK_FLAG_HAS_RUN;

    memcpy(out_buf, SAVEPACK_MAGIC, 8);
    put_u32(out_buf + 8, SAVEPACK_VERSION);
    put_u32(out_buf + 12, flags);
    put_u32(out_buf + 16, (uint32_t)profile_len);
    put_u32(out_buf + 20, (uint32_t)run_len);

    size_t pos = SAVEPACK_HEADER_SIZE;
    if (profile_len > 0)
    {
        memcpy(out_buf + pos, profile_data, profile_len);
        pos += profile_len;
    }
    if (run_len > 0)
    {
        memcpy(out_buf + pos, run_data, run_len);
        pos += run_len;
    }

    uint32_t checksum = save_checksum(out_buf + 8, pos - 8);
    put_u32(out_buf + pos, checksum);

    if (out_written != NULL) *out_written = total;
    return true;
}

bool save_pack_decode(const uint8_t *buf, size_t buf_size, struct SavePackView *view)
{
    if (buf == NULL || view == NULL) return false;
    memset(view, 0, sizeof(*view));

    if (buf_size < (size_t)(SAVEPACK_HEADER_SIZE + SAVEPACK_TRAILER_SIZE)) return false;
    if (memcmp(buf, SAVEPACK_MAGIC, 8) != 0) return false;

    uint32_t version = get_u32(buf + 8);
    if (version != SAVEPACK_VERSION) return false;

    uint32_t flags = get_u32(buf + 12);
    uint32_t profile_len = get_u32(buf + 16);
    uint32_t run_len = get_u32(buf + 20);

    bool has_profile = (flags & SAVEPACK_FLAG_HAS_PROFILE) != 0;
    bool has_run = (flags & SAVEPACK_FLAG_HAS_RUN) != 0;

    if (has_profile && profile_len != PROFILE_FILE_SIZE) return false;
    if (!has_profile && profile_len != 0) return false;
    if (has_run && (run_len == 0 || run_len > SAVEPACK_MAX_RUN_SIZE)) return false;
    if (!has_run && run_len != 0) return false;

    size_t body_end = (size_t)SAVEPACK_HEADER_SIZE + (size_t)profile_len + (size_t)run_len;
    size_t total = body_end + (size_t)SAVEPACK_TRAILER_SIZE;
    if (total > buf_size) return false;

    uint32_t stored = get_u32(buf + body_end);
    uint32_t actual = save_checksum(buf + 8, body_end - 8);
    if (stored != actual) return false;

    view->has_profile = has_profile;
    view->has_run = has_run;
    if (has_profile)
    {
        view->profile_data = buf + SAVEPACK_HEADER_SIZE;
        view->profile_len = profile_len;
    }
    if (has_run)
    {
        view->run_data = buf + SAVEPACK_HEADER_SIZE + profile_len;
        view->run_len = run_len;
    }
    return true;
}

bool save_pack_has_valid_run_header(const uint8_t *buf, size_t buf_size)
{
    if (buf == NULL || buf_size < 12) return false;
    if (memcmp(buf, RUN_SAVE_MAGIC, 8) != 0) return false;
    return save_version_readable(get_u32(buf + 8));
}

void save_pack_format_detail(bool has_run, int ante, int round, int wealth,
                             uint32_t runs, uint32_t wins,
                             char *out, size_t out_size)
{
    if (out == NULL || out_size == 0) return;
    if (has_run)
    {
        if (ante > 0 && round > 0)
        {
            snprintf(out, out_size, "Ante %d, Round %d ($%d) | Wins: %u",
                     ante, round, wealth, (unsigned)wins);
        }
        else
        {
            snprintf(out, out_size, "Run Checkpoint | Wins: %u", (unsigned)wins);
        }
    }
    else
    {
        snprintf(out, out_size, "Profile | Runs: %u, Wins: %u",
                 (unsigned)runs, (unsigned)wins);
    }
}

enum SaveMigrationAction save_pack_decide_migration(enum SaveNativeStatus native_status,
                                                    bool has_legacy_profile,
                                                    bool has_legacy_run)
{
    if (native_status == SAVE_NATIVE_OK) return SAVE_MIGRATE_USE_NATIVE;
    if (native_status == SAVE_NATIVE_NO_DATA)
    {
        if (has_legacy_profile || has_legacy_run) return SAVE_MIGRATE_FROM_LEGACY;
        return SAVE_MIGRATE_FRESH_NATIVE;
    }
    return SAVE_MIGRATE_FALLBACK_LEGACY;
}

bool save_pack_should_delete_legacy_file(bool native_active, bool migrated_from_legacy)
{
    return !native_active && !migrated_from_legacy;
}

enum SaveNativeStatus save_pack_apply_stale_marker(enum SaveNativeStatus native_status,
                                                   bool stale_marker, bool has_legacy_profile)
{
    // A readable native copy is older than the legacy snapshot written after a failed native write.
    if (native_status == SAVE_NATIVE_OK && stale_marker && has_legacy_profile) return SAVE_NATIVE_NO_DATA;
    return native_status;
}

int save_slot_clamp(int slot)
{
    if (slot < 0) return 0;
    if (slot >= SAVEPACK_SLOT_COUNT) return SAVEPACK_SLOT_COUNT - 1;
    return slot;
}

const char *save_slot_name(int slot)
{
    static const char *const names[SAVEPACK_SLOT_COUNT] = { "0000", "0001", "0002" };
    return names[save_slot_clamp(slot)];
}

void save_slot_legacy_name(int slot, const char *stem, const char *ext, char *out, size_t out_size)
{
    if (out == NULL || out_size == 0) return;
    slot = save_slot_clamp(slot);
    if (slot == 0) snprintf(out, out_size, "%s.%s", stem, ext);
    else snprintf(out, out_size, "%s%d.%s", stem, slot, ext);
}

int save_slot_parse(const uint8_t *buf, size_t size)
{
    if (buf == NULL || size < 1) return 0;
    if (buf[0] < '0' || buf[0] > '0' + SAVEPACK_SLOT_COUNT - 1) return 0;
    return buf[0] - '0';
}

uint8_t save_slot_encode(int slot)
{
    return (uint8_t)('0' + save_slot_clamp(slot));
}
