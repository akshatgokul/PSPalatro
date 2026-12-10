#pragma once

// audio.h — BGM + SFX engine. One stereo callback channel mixes the streaming
// BGM (one vorbis stream open at a time, fade-out/fade-in on track switch) with
// MIX_VOICES pre-decoded mono SFX voices. Every call is a safe no-op when the
// `audio` setting is off or a sound failed to load.

#include <stddef.h>
#include <stdbool.h>

// BGM tracks (resources/sounds/music1..5.ogg), picked by game stage like vanilla:
// booster arcana/spectral -> ARCANA, celestial -> CELESTIAL, shop -> SHOP,
// boss blind -> BOSS, everything else -> MENU.
enum MusicStage
{
    MUSIC_NONE = -1,
    MUSIC_MENU,
    MUSIC_ARCANA,
    MUSIC_CELESTIAL,
    MUSIC_SHOP,
    MUSIC_BOSS,
    MUSIC_COUNT
};

// One entry per decoded file in resources/sounds/ (name in audio.c).
enum SfxId
{
    SFX_BUTTON,         // menu buttons
    SFX_CANCEL,         // cancel / can't afford
    SFX_CARD_SELECT,    // card1: select a card
    SFX_CARD_DESELECT,  // card3
    SFX_CARD_FAN,       // cardFan2: deal / draw
    SFX_CARD_SLIDE1,    // play hand
    SFX_CARD_SLIDE2,    // discard
    SFX_CHIPS1,         // +chips (escalate pitch per scored card)
    SFX_CHIPS2,         // chips popup / blind reward line
    SFX_MULTHIT1,       // +mult (escalate pitch)
    SFX_MULTHIT2,       // xmult
    SFX_COIN1,          // +$
    SFX_COIN2,          // buy, reroll
    SFX_COIN3,          // gold card / interest (random pitch 0.9-1.1)
    SFX_FOIL1,          // foil edition
    SFX_FOIL2,
    SFX_GENERIC1,       // generic popup / joker flip
    SFX_GLASS1,         // glass shatter (pick 1 or 2)
    SFX_GLASS2,
    SFX_GOLD_SEAL,      // gold seal
    SFX_GONG,           // boss blind appears
    SFX_HIGHLIGHT1,     // button highlight / hover
    SFX_HIGHLIGHT2,
    SFX_HOLO,           // holographic edition
    SFX_NEGATIVE,       // negative edition
    SFX_OTHER1,         // voucher redeem / skip tag
    SFX_PAPER,          // sell / paper
    SFX_POLYCHROME,     // polychrome edition
    SFX_SLICE,          // card destroyed
    SFX_TAROT1,         // tarot / planet / spectral use
    SFX_TAROT2,         // consumable used, joker effect
    SFX_TIMPANI,        // joker triggers
    SFX_WHOOSH,         // transitions
    SFX_WIN,            // blind cleared / run won
    SFX_CRUMPLE,        // card removed from deck
    SFX_COUNT
};

#define SFX_BUDGET_BYTES (1500 * 1024)

// Read music_volume / sfx_volume (0-10) from settings.ini; missing keys keep
// the defaults. Opens the audio device.
void audio_init();
// Stop the device and free everything.
void audio_end();
// Call once per frame from the main loop: decodes BGM and drives the fades.
void audio_update();

// Decode the SFX bank from the (already open) archive. Missing sounds are skipped.
void audio_load_sfx();

// Request a BGM track; the current one fades out, the new one loads and fades in.
void audio_set_music_stage(enum MusicStage stage);

// Vanilla PITCH_MOD: 1 normally, 0.5 on Game Over. The BGM speed (pitch and tempo
// together) slews from its current value toward MIX_BGM_BASE_SPEED * pitch_mod.
void audio_set_music_pitch_mod(float pitch_mod);
// What the game last asked for, and the track being decoded (MUSIC_NONE while
// the previous track is still fading out).
enum MusicStage audio_get_requested_stage();
enum MusicStage audio_get_playing_track();
// Music timeline: every track plays from (clock mod its length), so a section change
// resumes the new track mid-song like vanilla. Position is the open track's playhead in
// source frames (-1 when `track` is not open); length is 0 until the track was opened once.
long long audio_get_track_position(enum MusicStage track);
long long audio_get_music_clock();
long long audio_get_track_length(enum MusicStage track);
// Effective BGM speed: MIX_BGM_BASE_SPEED (0.7) normally, 0.35 once Game Over has settled.
float audio_get_music_speed();

// pitch 1.0 = normal; <= 0 means 1.0. Clamped to 0.25-4.
void audio_play_sfx(enum SfxId id, float pitch);

void audio_set_music_volume(int volume);    // 0-10
void audio_set_sfx_volume(int volume);      // 0-10
int audio_get_music_volume();
int audio_get_sfx_volume();
// Write both volumes back into settings.ini, keeping every other line.
bool audio_save_volumes();

// Bytes held by audio: decoded SFX bank + the current BGM file.
size_t audio_allocated_bytes();
