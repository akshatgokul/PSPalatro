#pragma once

// core/flow.h — pure decisions behind the menu / save / audio wiring, kept
// free of platform code so the host suite can test them.

#include <stddef.h>
#include "state.h"
#include "audio_mix.h"

// Music track for a game state; the values match enum MusicStage in audio.h.
// Mirrors modulate_sound() in the real game: any open pack plays music2
// (arcana) except celestial (music3), the shop plays music4, a Boss Blind
// round music5, everything else music1. Deck/run info overlays keep the
// current track (FLOW_TRACK_KEEP).
#define FLOW_TRACK_KEEP         (-1)
#define FLOW_TRACK_MENU         0
#define FLOW_TRACK_ARCANA       1
#define FLOW_TRACK_CELESTIAL    2
#define FLOW_TRACK_SHOP         3
#define FLOW_TRACK_BOSS         4

int flow_music_track(int stage, int sub_stage, int booster_type, bool boss_round);

// Vanilla G.PITCH_MOD: music slows to half speed on the game-over screen, otherwise 1.0. The audible
// BGM speed is MIX_BGM_BASE_SPEED (0.7, vanilla's per-track pitch) times that.
#define FLOW_PITCH_NORMAL       1.0f
#define FLOW_PITCH_GAME_OVER    0.5f

bool flow_music_game_over(int stage, int sub_stage);
float flow_music_pitch_target(bool game_over);
// Steady-state BGM speed for mix_speed_step(): 0.7, or 0.35 on game over.
float flow_music_speed(bool game_over);
// One frame of vanilla's smoothing: current*(1-dt) + dt*target, dt clamped to [0, 1].
float flow_music_pitch_step(float current, float target, float dt);

// Snapshots (pause -> Main Menu, HOME quit, suspend) are written only at stable points, see
// Blind Select (stage start), the pick-hand state and the main shop (live: the hand,
// stock and counters are stored) while no score/animation event is running. Anything else (cash-out, open
// pack, win/lose panels, overlays) keeps the last checkpoint on disk.
enum FlowSnapshot
{
    FLOW_SNAP_NO,       // never at this stage: do not retry
    FLOW_SNAP_WAIT,      // right stage, but an event is running: retry after it settles
    FLOW_SNAP_NOW
};

// True while an automated event is on the stack, an entity event (popup/move) is active or cards are mid-play.
bool flow_busy(int automated_stack_pos, int entity_events, int played_cards);
enum FlowSnapshot flow_snapshot(int stage, int sub_stage, bool busy);
bool flow_can_snapshot(int stage, int sub_stage, bool busy);
// Stage-start snapshots re-run the stage set-up on load; live ones resume in place.
bool flow_snapshot_is_live(int stage);

// Wrap `value + delta` into [0, count). count <= 0 returns 0.
int flow_wrap(int value, int delta, int count);

// Highest selectable stake: all of them with Unlock All, otherwise the
// profile's unlock level (a win at stake N opens N+1). Always within range.
int flow_max_stake(bool unlock_all, int profile_stake_unlocked);

// Run seed text: 1..FLOW_SEED_MAX characters from FLOW_SEED_CHARS.
#define FLOW_SEED_MAX       8
#define FLOW_SEED_CHARS     "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"
#define FLOW_SEED_CHAR_COUNT 36

bool flow_seed_valid(const char *seed);
bool flow_seed_append(char *seed, char c);      // false when full or `c` is not in FLOW_SEED_CHARS
void flow_seed_backspace(char *seed);
// Fills `out` (FLOW_SEED_MAX + 1 bytes) with a seed derived only from `entropy`.
void flow_seed_random(uint32_t entropy, char *out);

// Rewrites settings.ini text so `key` reads `value`: the existing line is
// replaced, other lines are kept byte for byte, a missing key is appended.
// Returns the output length, or 0 when `out` (capacity `out_cap`) is too small.
size_t flow_ini_set(const char *in, size_t in_len, const char *key, const char *value, char *out, size_t out_cap);
