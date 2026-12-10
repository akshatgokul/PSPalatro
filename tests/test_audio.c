// tests/test_audio.c — pure mixing math: resample, volume, crossfade, clipping, voices.

#include "tests.h"
#include "../src/core/audio_mix.h"

int test_audio(void)
{
    g_test_failures = 0;

    // pitch step / resample length (SFX are stored at 22050 Hz, output 44100)
    TEST_ASSERT_EQ_INT(mix_pitch_step(1.0f, 22050, 44100), 32768);
    TEST_ASSERT_EQ_INT(mix_pitch_step(2.0f, 22050, 44100), 65536);
    TEST_ASSERT_EQ_INT(mix_pitch_step(1.0f, 44100, 44100), 65536);
    TEST_ASSERT_EQ_INT(mix_pitch_step(0.0f, 44100, 44100), 65536 / 4);    // clamped low
    TEST_ASSERT_EQ_INT(mix_pitch_step(100.0f, 44100, 44100), 65536 * 4);  // clamped high
    TEST_ASSERT_EQ_INT(mix_resampled_frames(1000, 32768), 2000);          // half rate -> 2x frames
    TEST_ASSERT_EQ_INT(mix_resampled_frames(1000, 65536), 1000);
    TEST_ASSERT_EQ_INT(mix_resampled_frames(1000, 131072), 500);          // octave up -> half length
    TEST_ASSERT_EQ_INT(mix_resampled_frames(1001, 131072), 501);          // rounds up
    TEST_ASSERT_EQ_INT(mix_resampled_frames(1000, 0), 0);

    // volume 0..10 -> Q8 gain
    TEST_ASSERT_EQ_INT(mix_volume_gain(0), 0);
    TEST_ASSERT_EQ_INT(mix_volume_gain(5), 128);
    TEST_ASSERT_EQ_INT(mix_volume_gain(10), MIX_GAIN_UNITY);
    TEST_ASSERT_EQ_INT(mix_volume_gain(-3), 0);
    TEST_ASSERT_EQ_INT(mix_volume_gain(99), MIX_GAIN_UNITY);
    {
        int16_t s[3] = { 1000, -1000, 32767 };
        mix_apply_gain(s, 3, 128);
        TEST_ASSERT_EQ_INT(s[0], 500);
        TEST_ASSERT_EQ_INT(s[1], -500);
        TEST_ASSERT_EQ_INT(s[2], 16383);
        mix_apply_gain(s, 3, 0);
        TEST_ASSERT_EQ_INT(s[0] | s[2], 0);
        int32_t acc[2];
        int16_t src[2] = { 2000, -2000 };
        mix_set_scaled(acc, src, 2, 64);
        TEST_ASSERT_EQ_INT(acc[0], 500);
        TEST_ASSERT_EQ_INT(acc[1], -500);
    }

    // music fade: vanilla v += (target - v) * dt * 3, monotonic, never overshoots
    {
        float dt = 1024.0f / 44100.0f, g = 1.0f, prev = 2.0f;
        int chunks = 0;
        while (g >= MIX_BGM_FADE_CUT && chunks < 1000)
        {
            g = mix_fade_gain(g, 0.0f, dt);
            TEST_ASSERT(g < prev && g >= 0.0f);
            prev = g;
            chunks++;
        }
        // e^(-3t) reaches 1/16 at t = ln(16)/3 = 0.924 s = ~39.8 chunks (discrete steps are slightly faster)
        TEST_ASSERT(chunks >= 36 && chunks <= 41);
        TEST_ASSERT_EQ_DBL(mix_fade_gain(0.0f, 1.0f, 1.0f / 3.0f), 1.0, 0.0001);   // one time constant step = full
        TEST_ASSERT_EQ_DBL(mix_fade_gain(0.0f, 1.0f, 10.0f), 1.0, 0.0001);         // capped, no overshoot
        TEST_ASSERT_EQ_DBL(mix_fade_gain(0.5f, 1.0f, 0.1f), 0.65, 0.0001);
        g = 0.0f;
        for (int i = 0; i < 14; i++) g = mix_fade_gain(g, 1.0f, dt);           // ~0.33 s: 1 - 1/e
        TEST_ASSERT(g > 0.6f && g < 0.66f);
    }

    // music clock: one timeline for every track, position = clock mod track length
    {
        const uint64_t len[5] = { 4000000, 3500017, 2999999, 4100003, 3333333 };   // different lengths
        TEST_ASSERT_EQ_INT((int)mix_music_position(0, len[0]), 0);
        TEST_ASSERT_EQ_INT((int)mix_music_position(123, 0), 0);
        TEST_ASSERT_EQ_INT((int)mix_music_position(4000000 + 5, len[0]), 5);
        for (int k = 0; k < 5; k++) TEST_ASSERT_EQ_INT((int)mix_music_position(10000000, len[k]), (int)(10000000 % len[k]));

        // clock advance per chunk = what the resampler consumes: 0.7x then a slew to 0.35x
        static int16_t src[8192 * 2];
        int16_t out[1024 * 2];
        uint32_t phase = 0;
        uint64_t clock = 0, q16 = 0;
        for (int c = 0; c < 200; c++)
        {
            float speed = c < 100 ? MIX_BGM_BASE_SPEED : MIX_BGM_BASE_SPEED * 0.5f;
            uint32_t step = mix_speed_step(speed);
            TEST_ASSERT(mix_resample_stereo_needed(phase, step, 1024) <= 8192);
            clock += (uint64_t)mix_resample_stereo(src, 8192, &phase, step, out, 1024);
            q16 += (uint64_t)step * 1024;
        }
        TEST_ASSERT_EQ_INT((int)clock, (int)(q16 >> 16));                       // exact, no drift
        TEST_ASSERT_EQ_DBL((double)clock, 100 * 1024 * 0.7 + 100 * 1024 * 0.35, 2.0);

        // A -> B -> A: a stream opened at mix_music_position and read along the clock (wrapping at its
        // length) is exactly where the analytic timeline says, and A resumes mid-song, not at 0
        uint64_t t = 0, pos_a = mix_music_position(t, len[0]);
        for (int c = 0; c < 6000; c++) { pos_a = (pos_a + 717) % len[0]; t += 717; }      // A plays
        uint64_t pos_b = mix_music_position(t, len[1]);
        TEST_ASSERT(pos_b != 0);
        for (int c = 0; c < 3000; c++) { pos_b = (pos_b + 358) % len[1]; t += 358; }      // B plays at half speed
        TEST_ASSERT_EQ_INT((int)pos_b, (int)mix_music_position(t, len[1]));
        uint64_t resume_a = mix_music_position(t, len[0]);
        TEST_ASSERT_EQ_INT((int)resume_a, (int)((6000ull * 717 + 3000ull * 358) % len[0]));
        TEST_ASSERT(resume_a != pos_a && resume_a > 1024);                    // not restarted
    }

    // clipping
    TEST_ASSERT_EQ_INT(mix_clip(0), 0);
    TEST_ASSERT_EQ_INT(mix_clip(32767), 32767);
    TEST_ASSERT_EQ_INT(mix_clip(32768), 32767);
    TEST_ASSERT_EQ_INT(mix_clip(-32768), -32768);
    TEST_ASSERT_EQ_INT(mix_clip(-99999), -32768);
    {
        int32_t acc[3] = { 70000, -70000, 123 };
        int16_t out[3];
        mix_finish(acc, out, 3);
        TEST_ASSERT_EQ_INT(out[0], 32767);
        TEST_ASSERT_EQ_INT(out[1], -32768);
        TEST_ASSERT_EQ_INT(out[2], 123);
    }

    // downmix + halve
    {
        int16_t st[8] = { 100, 300, 500, 700, -100, -100, 40, 40 };   // 4 stereo frames
        int16_t mono[2];
        TEST_ASSERT_EQ_INT(mix_downmix_half(st, 2, 4, mono), 2);
        TEST_ASSERT_EQ_INT(mono[0], 400);
        TEST_ASSERT_EQ_INT(mono[1], -30);
        int16_t m[3] = { 10, 20, 30 };                                // odd frame count drops the tail
        TEST_ASSERT_EQ_INT(mix_downmix_half(m, 1, 3, mono), 1);
        TEST_ASSERT_EQ_INT(mono[0], 15);
    }

    // voice render: pitch 1 at same rate plays the source; octave up skips every other frame
    {
        int16_t pcm[4] = { 100, 200, 300, 400 };
        struct MixVoice v = { 0 };
        int32_t acc[16] = { 0 };

        mix_voice_start(&v, pcm, 4, 65536, 1);
        mix_voice_render(&v, acc, 6, MIX_GAIN_UNITY);
        TEST_ASSERT_EQ_INT(acc[0], 100);
        TEST_ASSERT_EQ_INT(acc[1], 100);
        TEST_ASSERT_EQ_INT(acc[6], 400);
        TEST_ASSERT_EQ_INT(acc[8], 0);       // finished: nothing past the end
        TEST_ASSERT(!v.active);

        for (int i = 0; i < 16; i++) acc[i] = 0;
        mix_voice_start(&v, pcm, 4, 131072, 2);
        mix_voice_render(&v, acc, 4, 128);
        TEST_ASSERT_EQ_INT(acc[0], 50);
        TEST_ASSERT_EQ_INT(acc[2], 150);
        TEST_ASSERT_EQ_INT(acc[4], 0);
        TEST_ASSERT(!v.active);

        for (int i = 0; i < 16; i++) acc[i] = 0;
        mix_voice_start(&v, pcm, 4, 65536, 3);   // adds on top of existing content
        acc[0] = 1000;
        mix_voice_render(&v, acc, 1, MIX_GAIN_UNITY);
        TEST_ASSERT_EQ_INT(acc[0], 1100);
        TEST_ASSERT(v.active);
    }

    // voice allocation: free first, then steal the oldest
    {
        struct MixVoice v[MIX_VOICES] = { { 0 } };
        int16_t pcm[1] = { 0 };
        TEST_ASSERT_EQ_INT(mix_voice_alloc(v, MIX_VOICES), 0);
        for (int i = 0; i < MIX_VOICES; i++)
        {
            int slot = mix_voice_alloc(v, MIX_VOICES);
            TEST_ASSERT_EQ_INT(slot, i);
            mix_voice_start(&v[slot], pcm, 1, 65536, 10 + i);
        }
        TEST_ASSERT_EQ_INT(mix_voice_alloc(v, MIX_VOICES), 0);          // all busy: oldest (seq 10)
        mix_voice_start(&v[0], pcm, 1, 65536, 100);
        TEST_ASSERT_EQ_INT(mix_voice_alloc(v, MIX_VOICES), 1);          // next oldest
        v[4].active = false;
        TEST_ASSERT_EQ_INT(mix_voice_alloc(v, MIX_VOICES), 4);          // a freed slot beats stealing
        v[2].seq = 0xFFFFFFF0u;                                          // sequence wrap: still oldest
        v[4].active = true;
        TEST_ASSERT_EQ_INT(mix_voice_alloc(v, MIX_VOICES), 2);
    }

    // saturation with many voices at full gain
    {
        int16_t pcm[1] = { 30000 };
        struct MixVoice v[MIX_VOICES] = { { 0 } };
        int32_t acc[2] = { 0, 0 };
        int16_t out[2];
        for (int i = 0; i < MIX_VOICES; i++)
        {
            mix_voice_start(&v[i], pcm, 1, 65536, i);
            mix_voice_render(&v[i], acc, 1, MIX_GAIN_UNITY);
        }
        mix_finish(acc, out, 2);
        TEST_ASSERT_EQ_INT(out[0], 32767);
        TEST_ASSERT_EQ_INT(out[1], 32767);
    }

    // BGM resampler: vanilla plays music at 0.7x (consumes ~0.7 source frames per output frame)
    {
        TEST_ASSERT_EQ_DBL(MIX_BGM_BASE_SPEED, 0.7, 0.0001);
        uint32_t step = mix_speed_step(MIX_BGM_BASE_SPEED);
        TEST_ASSERT_EQ_INT(step, 45875);                     // 0.7 in Q16
        TEST_ASSERT_EQ_INT(mix_speed_step(1.0f), 65536);
        TEST_ASSERT_EQ_INT(mix_speed_step(0.0f), 6554);      // clamped to 0.1
        TEST_ASSERT_EQ_INT(mix_speed_step(99.0f), 262144);   // clamped to 4

        int16_t src[400 * 2];
        for (int i = 0; i < 400; i++) { src[i * 2] = (int16_t)(i * 10); src[i * 2 + 1] = (int16_t)(-i * 10); }

        int16_t dst[100 * 2];
        uint32_t phase = 0;
        TEST_ASSERT(mix_resample_stereo_needed(phase, step, 100) <= 400);
        int consumed = mix_resample_stereo(src, 400, &phase, step, dst, 100);

        // 100 output frames at 0.7 advance 70 source frames (69 whole + a fraction, Q16 rounding)
        TEST_ASSERT(consumed == 69 || consumed == 70);
        TEST_ASSERT_EQ_DBL((double)consumed + phase / 65536.0, 70.0, 0.001);
        TEST_ASSERT_EQ_INT(dst[0], 0);                       // frame 0 = src 0
        TEST_ASSERT(dst[1 * 2] >= 6 && dst[1 * 2] <= 7);     // frame 1 = src 0.7 -> ~7
        TEST_ASSERT(dst[10 * 2] >= 69 && dst[10 * 2] <= 70); // frame 10 = src 7.0 -> ~70
        TEST_ASSERT(dst[10 * 2 + 1] <= -69 && dst[10 * 2 + 1] >= -70);
        TEST_ASSERT(dst[99 * 2] >= 692 && dst[99 * 2] <= 693);

        // a monotonic ramp stays monotonic (no jumps from the interpolation)
        for (int i = 1; i < 100; i++) TEST_ASSERT(dst[i * 2] >= dst[(i - 1) * 2]);

        // chunk boundaries are seamless: two 50-frame calls equal one 100-frame call exactly
        int16_t a[50 * 2], b[50 * 2];
        uint32_t ph = 0;
        int c1 = mix_resample_stereo(src, 400, &ph, step, a, 50);
        int c2 = mix_resample_stereo(src + c1 * 2, 400 - c1, &ph, step, b, 50);
        TEST_ASSERT_EQ_INT(c1 + c2, consumed);
        TEST_ASSERT_EQ_INT(ph, phase);
        TEST_ASSERT(memcmp(a, dst, sizeof(a)) == 0);
        TEST_ASSERT(memcmp(b, dst + 100, sizeof(b)) == 0);

        // 1.0 speed is a straight copy and consumes exactly dst_frames
        uint32_t p1 = 0;
        int16_t copy[100 * 2];
        TEST_ASSERT_EQ_INT(mix_resample_stereo(src, 400, &p1, mix_speed_step(1.0f), copy, 100), 100);
        TEST_ASSERT(memcmp(copy, src, sizeof(copy)) == 0);

        // game-over speed (vanilla pitch 0.7 x 0.5 = 0.35) consumes half as many frames
        uint32_t p2 = 0;
        int half = mix_resample_stereo(src, 400, &p2, mix_speed_step(MIX_BGM_BASE_SPEED * 0.5f), dst, 100);
        TEST_ASSERT(half == 34 || half == 35);

        // reading never runs past the end of the source
        uint32_t p3 = 0;
        mix_resample_stereo(src, 10, &p3, step, dst, 100);
        TEST_ASSERT_EQ_INT(dst[99 * 2], src[9 * 2]);

        // a long run never drifts: 1000 chunks of 1024 output frames consume 1000*1024*0.7 source frames
        uint32_t pl = 0;
        long total = 0;
        static int16_t big[3000 * 2];
        static int16_t out[1024 * 2];
        for (int k = 0; k < 1000; k++) total += mix_resample_stereo(big, 3000, &pl, step, out, 1024);
        TEST_ASSERT(total >= 716790 && total <= 716810);
    }

    if (g_test_failures == 0) printf("test_audio: OK\n");
    return g_test_failures;
}
