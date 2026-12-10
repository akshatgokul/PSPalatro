#include "global.h"
#include "audio.h"
#include "core/audio_mix.h"

#include <vorbis/vorbisfile.h>

#define AUDIO_OUT_RATE      44100
#define AUDIO_FRAMES        1024                    // frames per callback (pspaudiolib default)
#define AUDIO_RING_CHUNKS   8                       // must be a power of two
#define SFX_QUEUE_SIZE      16                      // must be a power of two

#define DEFAULT_MUSIC_VOLUME 7
#define DEFAULT_SFX_VOLUME   10

// ---- Ogg Vorbis memory source -------------------------------------------

struct OggMem
{
    const uint8_t *base;
    size_t size;
    size_t pos;
};

static size_t ogg_mem_read(void *dst, size_t size, size_t count, void *src)
{
    struct OggMem *m = (struct OggMem *)src;
    size_t items = size ? (m->size - m->pos) / size : 0;
    if (items > count) items = count;
    memcpy(dst, m->base + m->pos, items * size);
    m->pos += items * size;
    return items;
}

static int ogg_mem_seek(void *src, ogg_int64_t to, int whence)
{
    struct OggMem *m = (struct OggMem *)src;
    ogg_int64_t target;
    switch (whence)
    {
        case SEEK_SET: target = to; break;
        case SEEK_CUR: target = (ogg_int64_t)m->pos + to; break;
        case SEEK_END: target = (ogg_int64_t)m->size + to; break;
        default: return -1;
    }
    if (target < 0 || target > (ogg_int64_t)m->size) return -1;
    m->pos = (size_t)target;
    return 0;
}

static int ogg_mem_close(void *src)
{
    return 0;
}

static long ogg_mem_tell(void *src)
{
    return (long)((struct OggMem *)src)->pos;
}

static const ov_callbacks g_ogg_callbacks = { ogg_mem_read, ogg_mem_seek, ogg_mem_close, ogg_mem_tell };

// ---- state ----------------------------------------------------------------

static int g_music_volume = DEFAULT_MUSIC_VOLUME;
static int g_sfx_volume = DEFAULT_SFX_VOLUME;

// BGM: decoded by audio_update (main thread) into a ring that the callback drains.
static struct
{
    uint8_t *data;
    struct OggMem src;
    OggVorbis_File vf;
} g_bgm;

// Decoded source frames waiting to be resampled to the output rate (BGM plays at MIX_BGM_BASE_SPEED).
#define BGM_STAGE_FRAMES    (AUDIO_FRAMES * 4 + 8)
static int16_t g_bgm_stage[BGM_STAGE_FRAMES * 2];
static int g_bgm_stage_frames;
static uint32_t g_bgm_phase;                    // Q16 fractional source position
static float g_bgm_speed = MIX_BGM_BASE_SPEED;     // effective speed, slewed toward g_bgm_speed_want
static float g_bgm_speed_want = MIX_BGM_BASE_SPEED;

static int16_t g_ring[AUDIO_RING_CHUNKS][AUDIO_FRAMES * 2];
static volatile unsigned g_ring_w, g_ring_r;        // free-running; w only by main, r only by callback

static enum MusicStage g_bgm_cur = MUSIC_NONE;      // track whose vorbis stream is open
static volatile enum MusicStage g_bgm_want = MUSIC_NONE;
static float g_bgm_gain;                            // fade gain of the open track (vanilla exponential slew)

// Shared music timeline (source frames): every track plays from clock mod its length, like
// vanilla where all five tracks run in sync and only their volumes change.
static uint64_t g_music_clock;
static uint64_t g_track_length[MUSIC_COUNT];        // ov_pcm_total, known once a track was opened

// SFX: pre-decoded mono PCM16 at half the source rate.
static struct
{
    int16_t *pcm;
    uint32_t frames;
    int rate;
} g_sfx[SFX_COUNT];
static size_t g_sfx_bytes;

static const char *const g_sfx_names[SFX_COUNT] = {
    [SFX_BUTTON] = "button", [SFX_CANCEL] = "cancel", [SFX_CARD_SELECT] = "card1",
    [SFX_CARD_DESELECT] = "card3", [SFX_CARD_FAN] = "cardFan2", [SFX_CARD_SLIDE1] = "cardSlide1",
    [SFX_CARD_SLIDE2] = "cardSlide2", [SFX_CHIPS1] = "chips1", [SFX_CHIPS2] = "chips2",
    [SFX_MULTHIT1] = "multhit1", [SFX_MULTHIT2] = "multhit2", [SFX_COIN1] = "coin1",
    [SFX_COIN2] = "coin2", [SFX_COIN3] = "coin3", [SFX_FOIL1] = "foil1", [SFX_FOIL2] = "foil2",
    [SFX_GENERIC1] = "generic1", [SFX_GLASS1] = "glass1", [SFX_GLASS2] = "glass2",
    [SFX_GOLD_SEAL] = "gold_seal", [SFX_GONG] = "gong", [SFX_HIGHLIGHT1] = "highlight1",
    [SFX_HIGHLIGHT2] = "highlight2", [SFX_HOLO] = "holo1", [SFX_NEGATIVE] = "negative",
    [SFX_OTHER1] = "other1", [SFX_PAPER] = "paper1", [SFX_POLYCHROME] = "polychrome1",
    [SFX_SLICE] = "slice1", [SFX_TAROT1] = "tarot1", [SFX_TAROT2] = "tarot2",
    [SFX_TIMPANI] = "timpani", [SFX_WHOOSH] = "whoosh1", [SFX_WIN] = "win",
    [SFX_CRUMPLE] = "crumple1",
};

// Play requests main -> callback; the callback owns the voices.
struct SfxReq
{
    int id;
    uint32_t step;
};
static struct SfxReq g_sfx_queue[SFX_QUEUE_SIZE];
static volatile unsigned g_sfx_q_head, g_sfx_q_tail;
static struct MixVoice g_voices[MIX_VOICES];
static uint32_t g_voice_seq;

// ---- callback (audio thread) ------------------------------------------------

static void audio_callback(void *buf, unsigned int length, void *userdata)
{
    int frames = length > AUDIO_FRAMES ? AUDIO_FRAMES : (int)length;
    int32_t acc[AUDIO_FRAMES * 2];

    if (g_ring_w != g_ring_r)
    {
        mix_set_scaled(acc, g_ring[g_ring_r & (AUDIO_RING_CHUNKS - 1)], frames * 2, mix_volume_gain(g_music_volume));
        g_ring_r++;
    }
    else
    {
        memset(acc, 0, sizeof(int32_t) * frames * 2);
        if (g_bgm_want != MUSIC_NONE) g_debug_info.audio_wait_read++;
    }

    while (g_sfx_q_tail != g_sfx_q_head)
    {
        const struct SfxReq *r = &g_sfx_queue[g_sfx_q_tail & (SFX_QUEUE_SIZE - 1)];
        mix_voice_start(&g_voices[mix_voice_alloc(g_voices, MIX_VOICES)], g_sfx[r->id].pcm, g_sfx[r->id].frames, r->step, g_voice_seq++);
        g_sfx_q_tail++;
    }
    for (int i = 0; i < MIX_VOICES; i++)
    {
        mix_voice_render(&g_voices[i], acc, frames, mix_volume_gain(g_sfx_volume));
    }

    mix_finish(acc, (int16_t *)buf, frames * 2);
    if (frames < (int)length) memset((int16_t *)buf + frames * 2, 0, (length - frames) * 4);
}

// ---- BGM ---------------------------------------------------------------------

static void bgm_close()
{
    if (g_bgm.data)
    {
        ov_clear(&g_bgm.vf);
        free(g_bgm.data);
        g_bgm.data = NULL;
    }
    g_bgm_stage_frames = 0;
    g_bgm_phase = 0;
}

static bool bgm_open(enum MusicStage stage)
{
    char name[40];
    size_t size = 0;
    sprintf(name, "resources/sounds/music%d.ogg", (int)stage + 1);
    g_bgm.data = archive_load_file_entry(name, &size);
    if (!g_bgm.data) return false;

    g_bgm.src.base = g_bgm.data;
    g_bgm.src.size = size;
    g_bgm.src.pos = 0;
    if (ov_open_callbacks(&g_bgm.src, &g_bgm.vf, NULL, 0, g_ogg_callbacks) != 0)
    {
        free(g_bgm.data);
        g_bgm.data = NULL;
        return false;
    }

    vorbis_info *vi = ov_info(&g_bgm.vf, -1);
    if (vi->channels != 2 || vi->rate != AUDIO_OUT_RATE)
    {
        bgm_close();
        return false;
    }

    // resume where this track's timeline is now instead of restarting it
    g_track_length[stage] = (uint64_t)ov_pcm_total(&g_bgm.vf, -1);
    if (ov_pcm_seek(&g_bgm.vf, (ogg_int64_t)mix_music_position(g_music_clock, g_track_length[stage])) != 0)
    {
        bgm_close();
        return false;
    }

    DEBUG_PRINTF("BGM %s opened (%u bytes)\n", name, (unsigned)size);
    return true;
}

// Append decoded stereo PCM16 to the staging buffer until it holds `frames` frames, looping at the
// end of the track. Returns false when the stream is unreadable.
static bool bgm_stage_fill(int frames)
{
    int errors = 0;
    while (g_bgm_stage_frames < frames)
    {
        char *p = (char *)g_bgm_stage + g_bgm_stage_frames * 4;
        int section;
        long ret = ov_read(&g_bgm.vf, p, (frames - g_bgm_stage_frames) * 4, 0, 2, 1, &section);
        if (ret > 0) g_bgm_stage_frames += (int)(ret / 4);
        else if (ret == 0) { if (ov_pcm_seek(&g_bgm.vf, 0) != 0) return false; }
        else if (++errors > 8) return false;                // corrupt data: give up on this chunk
    }
    return true;
}

// Fill one ring chunk with stereo PCM16 at the current BGM speed, looping at the end of the track.
static void bgm_decode(int16_t *dst)
{
    uint32_t step = mix_speed_step(g_bgm_speed);
    int need = mix_resample_stereo_needed(g_bgm_phase, step, AUDIO_FRAMES);
    if (need > BGM_STAGE_FRAMES || !bgm_stage_fill(need))
    {
        memset(dst, 0, AUDIO_FRAMES * 4);
        return;
    }

    int consumed = mix_resample_stereo(g_bgm_stage, g_bgm_stage_frames, &g_bgm_phase, step, dst, AUDIO_FRAMES);
    g_music_clock += (uint64_t)consumed;
    g_bgm_stage_frames -= consumed;
    memmove(g_bgm_stage, g_bgm_stage + consumed * 2, (size_t)g_bgm_stage_frames * 4);

    // vanilla PITCH_MOD slew, once per chunk: speed = speed * (1 - dt) + dt * target
    g_bgm_speed += (g_bgm_speed_want - g_bgm_speed) * ((float)AUDIO_FRAMES / AUDIO_OUT_RATE);
    if (fabsf(g_bgm_speed - g_bgm_speed_want) < 0.001f) g_bgm_speed = g_bgm_speed_want;
}

static void bgm_update()
{
    enum MusicStage want = g_bgm_want;

    if (g_bgm_cur == MUSIC_NONE)
    {
        if (want == MUSIC_NONE) return;
        if (!bgm_open(want))
        {
            DEBUG_PRINTF("BGM %d failed to load\n", (int)want);
            g_bgm_want = MUSIC_NONE;
            return;
        }
        g_bgm_cur = want;
        g_bgm_gain = 0.0f;
    }

    for (int n = 0; n < 2; n++)
    {
        if (g_ring_w - g_ring_r >= AUDIO_RING_CHUNKS || g_bgm_cur == MUSIC_NONE)
        {
            if (g_bgm_cur != MUSIC_NONE) g_debug_info.audio_wait_write++;
            return;
        }

        int16_t *dst = g_ring[g_ring_w & (AUDIO_RING_CHUNKS - 1)];
        bgm_decode(dst);
        g_bgm_gain = mix_fade_gain(g_bgm_gain, g_bgm_want == g_bgm_cur ? 1.0f : 0.0f, (float)AUDIO_FRAMES / AUDIO_OUT_RATE);
        if (g_bgm_gain < 0.999f) mix_apply_gain(dst, AUDIO_FRAMES * 2, (int)(g_bgm_gain * MIX_GAIN_UNITY));
        g_ring_w++;

        if (g_bgm_want != g_bgm_cur && g_bgm_gain < MIX_BGM_FADE_CUT)
        {
            bgm_close();                                    // quiet now: the next track opens on the next update
            g_bgm_cur = MUSIC_NONE;
        }
    }
}

// ---- SFX bank ------------------------------------------------------------------

static bool sfx_read(OggVorbis_File *vf, int id)
{
    vorbis_info *vi = ov_info(vf, -1);
    int channels = vi->channels;
    ogg_int64_t total = ov_pcm_total(vf, -1);
    if (channels < 1 || channels > 2 || total <= 0) return false;

    uint32_t out_frames = (uint32_t)(total / 2);
    if (g_sfx_bytes + out_frames * sizeof(int16_t) > SFX_BUDGET_BYTES) return false;

    size_t raw_bytes = (size_t)total * channels * sizeof(int16_t);
    int16_t *raw = (int16_t *)malloc(raw_bytes);
    int16_t *mono = (int16_t *)malloc(out_frames * sizeof(int16_t));
    if (!raw || !mono)
    {
        free(raw);
        free(mono);
        return false;
    }

    size_t got = 0;
    while (got < raw_bytes)
    {
        int section;
        long ret = ov_read(vf, (char *)raw + got, (int)(raw_bytes - got), 0, 2, 1, &section);
        if (ret <= 0) break;
        got += ret;
    }

    g_sfx[id].frames = mix_downmix_half(raw, channels, (uint32_t)(got / (channels * sizeof(int16_t))), mono);
    g_sfx[id].pcm = mono;
    g_sfx[id].rate = (int)vi->rate / 2;
    g_sfx_bytes += g_sfx[id].frames * sizeof(int16_t);
    free(raw);
    return true;
}

static void sfx_load(int id)
{
    char name[48];
    size_t size = 0;
    sprintf(name, "resources/sounds/%s.ogg", g_sfx_names[id]);
    uint8_t *data = archive_load_file_entry(name, &size);
    if (!data) return;

    struct OggMem src = { data, size, 0 };
    OggVorbis_File vf;
    if (ov_open_callbacks(&src, &vf, NULL, 0, g_ogg_callbacks) == 0)
    {
        if (!sfx_read(&vf, id)) DEBUG_PRINTF("SFX %s skipped\n", name);
        ov_clear(&vf);
    }
    free(data);
}

void audio_load_sfx()
{
    for (int id = 0; id < SFX_COUNT; id++)
    {
        if (!g_sfx[id].pcm) sfx_load(id);
    }
    DEBUG_PRINTF("SFX bank: %u bytes\n", (unsigned)g_sfx_bytes);
}

// ---- settings --------------------------------------------------------------------

// settings.ini is also read by game_init_load_file_values, which ignores keys it
// does not know, so the volume keys live only here.
static void audio_load_settings()
{
    char buffer[128];
    enum IniTokenType token;

    if (!ini_open("settings.ini")) return;
    do
    {
        token = ini_read_token(buffer, 128);
        if (token != INI_TOKEN_KEY) continue;

        int *dst = !strcmp(buffer, "music_volume") ? &g_music_volume : !strcmp(buffer, "sfx_volume") ? &g_sfx_volume : NULL;
        if (ini_read_token(buffer, 128) == INI_TOKEN_VALUE && dst) *dst = CLAMP(atoi(buffer), 0, MIX_VOLUME_MAX);
    } while (token != INI_TOKEN_EOF && token != INI_TOKEN_ERROR);
    ini_close();
}

bool audio_save_volumes()
{
    char *in = NULL, *out;
    long n = 0;
    bool ok = false;

    FILE *f = fopen("settings.ini", "rb");
    if (f)
    {
        fseek(f, 0, SEEK_END);
        n = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (n < 0 || n > 8192) { fclose(f); return false; }     // not a settings file we should rewrite
        in = (char *)malloc(n + 1);
        if (in && fread(in, 1, n, f) != (size_t)n) { free(in); in = NULL; }
        fclose(f);
        if (!in) return false;
        in[n] = '\0';
    }

    out = (char *)malloc(n + 64);
    if (!out) { free(in); return false; }

    // shortcut: matches keys only at the start of a line, like the shipped settings.ini
    long o = 0;
    for (long i = 0; i < n;)
    {
        long e = i;
        while (e < n && in[e] != '\n') e++;
        if (e < n) e++;
        if (strncmp(in + i, "music_volume", 12) && strncmp(in + i, "sfx_volume", 10))
        {
            memcpy(out + o, in + i, e - i);
            o += e - i;
        }
        i = e;
    }
    if (o > 0 && out[o - 1] != '\n') out[o++] = '\n';
    o += sprintf(out + o, "music_volume = %d\nsfx_volume = %d\n", g_music_volume, g_sfx_volume);

    f = fopen("settings.ini", "wb");
    if (f)
    {
        ok = fwrite(out, 1, o, f) == (size_t)o;
        fclose(f);
    }
    free(in);
    free(out);
    return ok;
}

void audio_set_music_volume(int volume) { g_music_volume = CLAMP(volume, 0, MIX_VOLUME_MAX); }
void audio_set_sfx_volume(int volume) { g_sfx_volume = CLAMP(volume, 0, MIX_VOLUME_MAX); }
int audio_get_music_volume() { return g_music_volume; }
int audio_get_sfx_volume() { return g_sfx_volume; }

// ---- public API ------------------------------------------------------------------

void audio_init()
{
    audio_load_settings();

    pspAudioInit();
    pspAudioSetChannelCallback(0, audio_callback, NULL);

    g_debug_info.audio_wait_read = 0;
    g_debug_info.audio_wait_write = 0;
}

void audio_update()
{
    bgm_update();
}

void audio_end()
{
    pspAudioEnd();
    audio_stop();
    for (int id = 0; id < SFX_COUNT; id++)
    {
        free(g_sfx[id].pcm);
        g_sfx[id].pcm = NULL;
    }
    g_sfx_bytes = 0;
}

void audio_set_music_stage(enum MusicStage stage)
{
    if (stage < MUSIC_NONE || stage >= MUSIC_COUNT) return;
    g_bgm_want = stage;
}

void audio_set_music_pitch_mod(float pitch_mod)
{
    g_bgm_speed_want = MIX_BGM_BASE_SPEED * pitch_mod;
}

enum MusicStage audio_get_requested_stage()
{
    return g_bgm_want;
}

enum MusicStage audio_get_playing_track()
{
    return g_bgm_cur == g_bgm_want ? g_bgm_cur : MUSIC_NONE;
}

long long audio_get_track_position(enum MusicStage track)
{
    if (track != g_bgm_cur || !g_bgm.data || g_track_length[track] == 0) return -1;
    long long len = (long long)g_track_length[track];
    long long pos = ((long long)ov_pcm_tell(&g_bgm.vf) - g_bgm_stage_frames) % len;    // staged frames are not heard yet
    return pos < 0 ? pos + len : pos;
}

long long audio_get_music_clock()
{
    return (long long)g_music_clock;
}

long long audio_get_track_length(enum MusicStage track)
{
    return track > MUSIC_NONE && track < MUSIC_COUNT ? (long long)g_track_length[track] : 0;
}

float audio_get_music_speed()
{
    return g_bgm_speed;
}

void audio_play_sfx(enum SfxId id, float pitch)
{
    if (!g_settings.audio || (unsigned)id >= SFX_COUNT || !g_sfx[id].pcm || g_sfx_volume == 0) return;
    if (g_sfx_q_head - g_sfx_q_tail >= SFX_QUEUE_SIZE) return;

    struct SfxReq *r = &g_sfx_queue[g_sfx_q_head & (SFX_QUEUE_SIZE - 1)];
    r->id = id;
    r->step = mix_pitch_step(pitch > 0.0f ? pitch : 1.0f, g_sfx[id].rate, AUDIO_OUT_RATE);
    g_sfx_q_head++;
}

size_t audio_allocated_bytes()
{
    return g_sfx_bytes + (g_bgm.data ? g_bgm.src.size : 0);
}

void audio_stop()
{
    g_bgm_want = MUSIC_NONE;
    g_bgm_cur = MUSIC_NONE;
    g_bgm_gain = 0.0f;
    g_ring_r = g_ring_w;
    bgm_close();
}
