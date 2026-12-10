#include "flow.h"

#include <string.h>

int flow_music_track(int stage, int sub_stage, int booster_type, bool boss_round)
{
    if (sub_stage == GAME_SUBSTAGE_DECK_INFO || sub_stage == GAME_SUBSTAGE_RUN_INFO) return FLOW_TRACK_KEEP;

    if (stage == GAME_STAGE_SHOP)
    {
        if (sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND || sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND)
        {
            return booster_type == BOOSTER_PACK_TYPE_CELESTIAL ? FLOW_TRACK_CELESTIAL : FLOW_TRACK_ARCANA;
        }
        return FLOW_TRACK_SHOP;
    }

    if (stage == GAME_STAGE_INGAME && boss_round) return FLOW_TRACK_BOSS;

    return FLOW_TRACK_MENU;
}

bool flow_music_game_over(int stage, int sub_stage)
{
    return stage == GAME_STAGE_INGAME && sub_stage == GAME_SUBSTAGE_INGAME_LOST_END;
}

float flow_music_pitch_target(bool game_over)
{
    return game_over ? FLOW_PITCH_GAME_OVER : FLOW_PITCH_NORMAL;
}

float flow_music_speed(bool game_over)
{
    return MIX_BGM_BASE_SPEED * flow_music_pitch_target(game_over);
}

float flow_music_pitch_step(float current, float target, float dt)
{
    if (dt < 0.0f) dt = 0.0f;
    if (dt > 1.0f) dt = 1.0f;
    return current * (1.0f - dt) + dt * target;
}

bool flow_busy(int automated_stack_pos, int entity_events, int played_cards)
{
    return automated_stack_pos >= 0 || entity_events > 0 || played_cards > 0;
}

enum FlowSnapshot flow_snapshot(int stage, int sub_stage, bool busy)
{
    if (stage == GAME_STAGE_BLINDS) return sub_stage == GAME_SUBSTAGE_BLINDS_DEFAULT ? FLOW_SNAP_NOW : FLOW_SNAP_NO;   // stage start: lossless even mid-event, as before
    bool stable = (stage == GAME_STAGE_INGAME && sub_stage == GAME_SUBSTAGE_INGAME_PICK_HAND) ||
                  (stage == GAME_STAGE_SHOP && sub_stage == GAME_SUBSTAGE_SHOP_MAIN);
    if (!stable) return FLOW_SNAP_NO;
    return busy ? FLOW_SNAP_WAIT : FLOW_SNAP_NOW;
}

bool flow_can_snapshot(int stage, int sub_stage, bool busy)
{
    return flow_snapshot(stage, sub_stage, busy) == FLOW_SNAP_NOW;
}

bool flow_snapshot_is_live(int stage)
{
    return stage != GAME_STAGE_BLINDS;
}

int flow_wrap(int value, int delta, int count)
{
    if (count <= 0) return 0;
    int v = (value + delta) % count;
    return v < 0 ? v + count : v;
}

int flow_max_stake(bool unlock_all, int profile_stake_unlocked)
{
    if (unlock_all) return STAKE_COUNT - 1;
    return CLAMP(profile_stake_unlocked, 0, STAKE_COUNT - 1);
}

bool flow_seed_valid(const char *seed)
{
    size_t len = strlen(seed);
    if (len < 1 || len > FLOW_SEED_MAX) return false;
    for (size_t i = 0; i < len; i++)
    {
        if (!memchr(FLOW_SEED_CHARS, seed[i], FLOW_SEED_CHAR_COUNT)) return false;
    }
    return true;
}

bool flow_seed_append(char *seed, char c)
{
    size_t len = strlen(seed);
    if (len >= FLOW_SEED_MAX || !memchr(FLOW_SEED_CHARS, c, FLOW_SEED_CHAR_COUNT)) return false;
    seed[len] = c;
    seed[len + 1] = '\0';
    return true;
}

void flow_seed_backspace(char *seed)
{
    size_t len = strlen(seed);
    if (len > 0) seed[len - 1] = '\0';
}

void flow_seed_random(uint32_t entropy, char *out)
{
    uint32_t x = entropy;
    for (int i = 0; i < FLOW_SEED_MAX; i++)
    {
        x = x * 1664525u + 1013904223u;
        out[i] = FLOW_SEED_CHARS[(x >> 16) % FLOW_SEED_CHAR_COUNT];
    }
    out[FLOW_SEED_MAX] = '\0';
}

// Length of the key at the start of a settings line (up to space, tab or '='), 0 for blank/comment lines.
static size_t ini_line_key_len(const char *line, size_t line_len)
{
    size_t n = 0;
    while (n < line_len && line[n] != ' ' && line[n] != '\t' && line[n] != '=' && line[n] != '\r' && line[n] != '\n') n++;
    return n;
}

size_t flow_ini_set(const char *in, size_t in_len, const char *key, const char *value, char *out, size_t out_cap)
{
    size_t key_len = strlen(key);
    size_t o = 0;
    bool replaced = false;

    for (size_t pos = 0; pos < in_len;)
    {
        size_t end = pos;
        while (end < in_len && in[end] != '\n') end++;
        size_t line_len = end - pos;           // excludes '\n'
        size_t next = end < in_len ? end + 1 : end;

        bool match = ini_line_key_len(in + pos, line_len) == key_len && !strncmp(in + pos, key, key_len);
        if (match)
        {
            if (replaced) { pos = next; continue; }   // drop duplicates of the key
            int n = snprintf(out + o, out_cap - o, "%s = %s\n", key, value);
            if (n < 0 || (size_t)n >= out_cap - o) return 0;
            o += (size_t)n;
            replaced = true;
        }
        else
        {
            size_t copy = next - pos;
            if (copy >= out_cap - o) return 0;
            memcpy(out + o, in + pos, copy);
            o += copy;
        }
        pos = next;
    }

    if (!replaced)
    {
        // keep the file newline-terminated before appending
        if (o > 0 && out[o - 1] != '\n')
        {
            if (o + 1 >= out_cap) return 0;
            out[o++] = '\n';
        }
        int n = snprintf(out + o, out_cap - o, "%s = %s\n", key, value);
        if (n < 0 || (size_t)n >= out_cap - o) return 0;
        o += (size_t)n;
    }

    return o;
}
