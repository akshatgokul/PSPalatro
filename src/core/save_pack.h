#pragma once

// core/save_pack.h — pure container packing and migration logic for native PSP savedata.
//
// Wraps the existing core/profile.h and core/save.h binary payloads into a single
// checksummed container stored inside PSP/SAVEDATA/PSPALATRO0000/SAVE.BIN:
//
//   magic[8] ("PSPLPACK")
//   version (u32 LE = 1)
//   flags   (u32 LE: bit 0 = has_profile, bit 1 = has_run)
//   profile_len (u32 LE)
//   run_len     (u32 LE)
//   profile_bytes[profile_len]
//   run_bytes[run_len]
//   checksum (u32 LE, FNV-1a over bytes [8 .. header + profile_len + run_len))
//
// Kept platform-free so all packing, validation, SFO formatting, and migration
// decisions are host-tested in tests/test_save.c.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SAVEPACK_VERSION        1u
#define SAVEPACK_HEADER_SIZE    24u     // magic(8) + version(4) + flags(4) + profile_len(4) + run_len(4)
#define SAVEPACK_TRAILER_SIZE   4u      // fnv1a checksum(4)
#define SAVEPACK_MAX_RUN_SIZE   (60u * 1024u)

#define SAVEPACK_FLAG_HAS_PROFILE   (1u << 0)
#define SAVEPACK_FLAG_HAS_RUN       (1u << 1)

struct SavePackView
{
    bool has_profile;
    bool has_run;
    const uint8_t *profile_data;
    size_t profile_len;
    const uint8_t *run_data;
    size_t run_len;
};

enum SaveNativeStatus
{
    SAVE_NATIVE_OK = 0,         // native savedata loaded and unpacked cleanly
    SAVE_NATIVE_NO_DATA,        // native utility works, but no slot exists yet
    SAVE_NATIVE_ERROR           // utility unavailable, I/O error, or corrupt data
};

enum SaveMigrationAction
{
    SAVE_MIGRATE_USE_NATIVE = 0,     // native save exists; ignore legacy files
    SAVE_MIGRATE_FROM_LEGACY,        // first launch with legacy file(s): import & write native
    SAVE_MIGRATE_FRESH_NATIVE,       // first launch with no legacy files: stay on native
    SAVE_MIGRATE_FALLBACK_LEGACY     // native unavailable/failed: fall back to file I/O
};

// Exact byte size of a packed container for the given sub-payload lengths.
size_t save_pack_size(size_t profile_len, size_t run_len);

// Rounds a payload size up to a 64-byte boundary (min 64) for PSP savedata DMA buffers.
size_t save_pack_aligned_size(size_t payload_size);

// Encodes profile and/or run payloads into `out_buf`. Writes exact byte count to `*out_written` if non-NULL.
bool save_pack_encode(bool has_profile, const uint8_t *profile_data, size_t profile_len,
                      bool has_run, const uint8_t *run_data, size_t run_len,
                      uint8_t *out_buf, size_t out_cap, size_t *out_written);

// Validates magic, version, bounds, and FNV-1a checksum; fills `view` with slices into `buf`.
// Accepts trailing padding bytes (e.g., 64-byte aligned savedata reads).
bool save_pack_decode(const uint8_t *buf, size_t buf_size, struct SavePackView *view);

// Checks whether a raw run save buffer starts with the current "PSPLATRO" magic and SAVE_VERSION.
bool save_pack_has_valid_run_header(const uint8_t *buf, size_t buf_size);

// Formats the PSP PARAM.SFO detail line shown in the XMB Save Data Utility.
void save_pack_format_detail(bool has_run, int ante, int round, int wealth,
                             uint32_t runs, uint32_t wins,
                             char *out, size_t out_size);

// Decides startup storage/migration action from native probe status and legacy file presence.
enum SaveMigrationAction save_pack_decide_migration(enum SaveNativeStatus native_status,
                                                    bool has_legacy_profile,
                                                    bool has_legacy_run);

// Legacy files next to EBOOT.PBP must stay untouched once native storage or migration is used.
bool save_pack_should_delete_legacy_file(bool native_active, bool migrated_from_legacy);

// A failed native write leaves a stale marker beside the legacy files (which then hold the full
// current snapshot). At boot the marker demotes a readable native copy to NO_DATA so the legacy
// snapshot is migrated over it. Without a legacy profile the snapshot is incomplete: native stays.
enum SaveNativeStatus save_pack_apply_stale_marker(enum SaveNativeStatus native_status,
                                                   bool stale_marker, bool has_legacy_profile);

// ---- profile slots ------------------------------------------------------------------------
// Three independent profiles (P1..P3). Each owns one savedata directory (PSPALATRO0000..0002) holding
// its stats and its run checkpoint. Slot 0 keeps the pre-slot legacy file names, so existing saves
// and legacy migration belong to P1.

#define SAVEPACK_SLOT_COUNT 3

// Out-of-range slots clamp to the nearest valid one.
int save_slot_clamp(int slot);

// savedata directory suffix for a slot: "0000", "0001", "0002".
const char *save_slot_name(int slot);

// Legacy-style file name for a slot: slot 0 is "<stem>.<ext>", slot N is "<stem>N.<ext>".
void save_slot_legacy_name(int slot, const char *stem, const char *ext, char *out, size_t out_size);

// Active-slot file contents: a single ASCII digit. Anything else means slot 0.
int save_slot_parse(const uint8_t *buf, size_t size);
uint8_t save_slot_encode(int slot);
