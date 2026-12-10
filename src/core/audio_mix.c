#include "audio_mix.h"

int16_t mix_clip(int32_t v)
{
    if (v > 32767) return 32767;
    if (v < -32768) return -32768;
    return (int16_t)v;
}

int mix_volume_gain(int volume)
{
    if (volume < 0) volume = 0;
    if (volume > MIX_VOLUME_MAX) volume = MIX_VOLUME_MAX;
    return volume * MIX_GAIN_UNITY / MIX_VOLUME_MAX;
}

uint32_t mix_pitch_step(float pitch, int src_rate, int out_rate)
{
    if (pitch < 0.25f) pitch = 0.25f;
    if (pitch > 4.0f) pitch = 4.0f;
    return (uint32_t)(pitch * (float)src_rate / (float)out_rate * (float)(1 << MIX_FRAC_BITS) + 0.5f);
}

uint32_t mix_resampled_frames(uint32_t src_frames, uint32_t step)
{
    if (step == 0) return 0;
    return (uint32_t)((((uint64_t)src_frames << MIX_FRAC_BITS) + step - 1) / step);
}

float mix_fade_gain(float gain, float target, float dt)
{
    float k = dt * MIX_BGM_FADE_RATE;
    if (k > 1.0f) k = 1.0f;
    return gain + (target - gain) * k;
}

uint64_t mix_music_position(uint64_t clock, uint64_t length)
{
    return length ? clock % length : 0;
}

void mix_apply_gain(int16_t *samples, int count, int gain)
{
    for (int i = 0; i < count; i++)
    {
        samples[i] = (int16_t)((samples[i] * gain) >> 8);
    }
}

void mix_set_scaled(int32_t *acc, const int16_t *src, int count, int gain)
{
    for (int i = 0; i < count; i++)
    {
        acc[i] = (src[i] * gain) >> 8;
    }
}

uint32_t mix_downmix_half(const int16_t *src, int channels, uint32_t frames, int16_t *dst)
{
    uint32_t out = frames / 2;
    for (uint32_t i = 0; i < out; i++)
    {
        int32_t sum = 0;
        for (int f = 0; f < 2; f++)
        {
            for (int c = 0; c < channels; c++)
            {
                sum += src[(i * 2 + f) * channels + c];
            }
        }
        dst[i] = (int16_t)(sum / (2 * channels));
    }
    return out;
}

int mix_voice_alloc(const struct MixVoice *voices, int n)
{
    int oldest = 0;
    for (int i = 0; i < n; i++)
    {
        if (!voices[i].active) return i;
        if ((int32_t)(voices[i].seq - voices[oldest].seq) < 0) oldest = i;
    }
    return oldest;
}

void mix_voice_start(struct MixVoice *v, const int16_t *pcm, uint32_t frames, uint32_t step, uint32_t seq)
{
    v->pcm = pcm;
    v->frames = frames;
    v->pos = 0;
    v->step = step;
    v->seq = seq;
    v->active = true;
}

void mix_voice_render(struct MixVoice *v, int32_t *acc, int frames, int gain)
{
    for (int i = 0; i < frames && v->active; i++)
    {
        uint64_t idx = v->pos >> MIX_FRAC_BITS;
        if (idx >= v->frames)
        {
            v->active = false;
            break;
        }
        int32_t s = (v->pcm[idx] * gain) >> 8;
        acc[i * 2] += s;
        acc[i * 2 + 1] += s;
        v->pos += v->step;
    }
}

void mix_finish(const int32_t *acc, int16_t *out, int count)
{
    for (int i = 0; i < count; i++)
    {
        out[i] = mix_clip(acc[i]);
    }
}

uint32_t mix_speed_step(float speed)
{
    if (speed < 0.1f) speed = 0.1f;
    if (speed > 4.0f) speed = 4.0f;
    return (uint32_t)(speed * 65536.0f + 0.5f);
}

int mix_resample_stereo_needed(uint32_t phase, uint32_t step, int dst_frames)
{
    if (dst_frames <= 0) return 0;
    return (int)(((uint64_t)phase + (uint64_t)(dst_frames - 1) * step) >> MIX_FRAC_BITS) + 2;
}

int mix_resample_stereo(const int16_t *src, int src_frames, uint32_t *phase, uint32_t step, int16_t *dst, int dst_frames)
{
    uint64_t pos = *phase;
    for (int i = 0; i < dst_frames; i++, pos += step)
    {
        int idx = (int)(pos >> MIX_FRAC_BITS);
        int frac = (int)(pos & 0xFFFF);
        int next = idx + 1;
        if (idx >= src_frames) idx = src_frames - 1;
        if (next >= src_frames) next = src_frames - 1;
        for (int ch = 0; ch < 2; ch++)
        {
            int a = src[idx * 2 + ch], b = src[next * 2 + ch];
            dst[i * 2 + ch] = (int16_t)(a + (int)(((int64_t)(b - a) * frac) >> MIX_FRAC_BITS));
        }
    }

    *phase = (uint32_t)(pos & 0xFFFF);
    return (int)(pos >> MIX_FRAC_BITS);
}
