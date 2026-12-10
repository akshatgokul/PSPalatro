#pragma once

// core/audio_mix.h — pure mixing math for the PSP audio engine (no PSP/vorbis
// dependencies, host-testable). Gains are Q8 fixed point (256 = unity), sample
// positions/steps are Q16. Stereo buffers are interleaved L,R.

#include <stdint.h>
#include <stdbool.h>

#define MIX_GAIN_UNITY   256
#define MIX_VOLUME_MAX   10
#define MIX_FRAC_BITS    16
#define MIX_VOICES       7      // SFX voice slots (BGM is mixed separately)

// A mono PCM16 voice. Plain data: the owner allocates the array.
struct MixVoice
{
    const int16_t *pcm;
    uint32_t frames;
    uint64_t pos;               // Q16 frame position
    uint32_t step;              // Q16 source frames per output frame
    uint32_t seq;               // start order, for stealing the oldest voice
    bool active;
};

int16_t mix_clip(int32_t v);

// 0..MIX_VOLUME_MAX -> Q8 gain (linear, like vanilla). Out of range is clamped.
int mix_volume_gain(int volume);

// Q16 playback step for a mono source; pitch is clamped to [0.25, 4].
uint32_t mix_pitch_step(float pitch, int src_rate, int out_rate);

// Output frames needed to play src_frames at the given step.
uint32_t mix_resampled_frames(uint32_t src_frames, uint32_t step);

// Vanilla plays every music track at pitch 0.7 (sound_manager.lua RESTART_MUSIC: args.per = 0.7).
#define MIX_BGM_BASE_SPEED   0.7f

// Q16 source-frames-per-output-frame step for BGM playback speed (clamped to [0.1, 4]).
uint32_t mix_speed_step(float speed);

// Source frames a stereo resample of dst_frames output frames reads, starting at the Q16
// fractional position `phase` (< 65536) and advancing `step` per output frame. Includes the
// neighbour frame used for interpolation.
int mix_resample_stereo_needed(uint32_t phase, uint32_t step, int dst_frames);

// Linear-interpolating stereo resampler for the BGM. Positions are Q16 integers, so splitting
// the output into chunks gives exactly the same samples as one call. Writes dst_frames frames to
// dst (interleaved L,R) reading src (src_frames >= mix_resample_stereo_needed()). On return
// *phase is the fractional start for the next call and the return value is how many whole
// source frames were consumed (drop them from the front of src before the next call).
int mix_resample_stereo(const int16_t *src, int src_frames, uint32_t *phase, uint32_t step, int16_t *dst, int dst_frames);

// Vanilla music volume slew (misc_functions.lua SET_SFX): v += (target - v) * dt * 3 per update,
// a ~0.33 s time constant. Returns the new gain; the step factor is capped at 1.
#define MIX_BGM_FADE_RATE   3.0f
float mix_fade_gain(float gain, float target, float dt);
// Gain below which a fading-out track is closed so the next one can open (one stream in RAM).
#define MIX_BGM_FADE_CUT    0.0625f

// Vanilla starts every music track together and loops them forever; only volumes change. The
// port keeps one clock in source frames (advanced by what the resampler consumes, so speed changes
// apply to every track) and plays track k from clock mod its length. length 0 -> 0.
uint64_t mix_music_position(uint64_t clock, uint64_t length);

// samples[i] = samples[i] * gain / 256, in place.
void mix_apply_gain(int16_t *samples, int count, int gain);

// acc[i] = src[i] * gain / 256 (stereo BGM into the accumulator).
void mix_set_scaled(int32_t *acc, const int16_t *src, int count, int gain);

// Halve the sample rate and mix down to mono: each output is the average of
// two consecutive frames (and of both channels). Returns frames written.
uint32_t mix_downmix_half(const int16_t *src, int channels, uint32_t frames, int16_t *dst);

// Index of a free voice, else the oldest active one (stolen). n > 0.
int mix_voice_alloc(const struct MixVoice *voices, int n);

void mix_voice_start(struct MixVoice *v, const int16_t *pcm, uint32_t frames, uint32_t step, uint32_t seq);

// Add the voice (centred) into the stereo accumulator for `frames` frames,
// nearest-neighbour resampling. Deactivates the voice when it runs out.
void mix_voice_render(struct MixVoice *v, int32_t *acc, int frames, int gain);

// Saturate the accumulator into PCM16 (`count` samples).
void mix_finish(const int32_t *acc, int16_t *out, int count);
