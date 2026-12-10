// In-engine self-test (make AUTOTEST=1). Every case drives the real game through
// main_frame() with pad input injected into input_update(), the same path the
// pad uses; test setup (forcing a joker/voucher/boss/pack, levelling hands so
// scripted play wins) goes through the game's own public functions.

#include "global.h"
#include "selftest.h"
#include "core/audio_mix.h"
#include "core/blinds.h"

#include <setjmp.h>

extern int g_automated_event_stack_pos;    // automated_events.c: -1 when no automated event runs
extern int g_allocated_graphic_bytes;      // graphics.c

#define LOG_FILE        "selftest.log"
#define DONE_FILE       "selftest_done.txt"
#define PROGRESS_FILE   "selftest_progress.txt"
#define MILESTONE_FILE  "selftest_milestone.txt"
#define TIMING_FILE     "selftest_timing.txt"   // per case: frames and wall ms

#define MEMORY_BUDGET   (18 * 1024 * 1024)
#define IDLE_TIMEOUT    6000                // frames
#define MILESTONE_HOLD  90                  // frames drawn every frame so the runner can capture
#define STRESS_STEPS    200

static FILE *g_log;
static int g_pass, g_fail;
static unsigned g_hold;                     // buttons injected on the next frame
static unsigned g_frames;
static int g_draw_hold;
static int g_milestone_seq;
static jmp_buf g_abort;                     // a stuck case jumps back to the driver
static const char *g_case_suite;
static char g_case_name[48];

// ---- logging -----------------------------------------------------------------

static void check(bool ok, const char *name, const char *fmt, ...)
{
    char detail[160];
    va_list args;
    va_start(args, fmt);
    vsnprintf(detail, sizeof(detail), fmt, args);
    va_end(args);
    if (ok) g_pass++;
    else g_fail++;
    fprintf(g_log, "%s %s/%s%s%s %s\n", ok ? "PASS" : "FAIL", g_case_suite, g_case_name, name[0] ? "." : "", name, detail);
    fflush(g_log);
}

static void write_text(const char *path, const char *text)
{
    FILE *f = fopen(path, "w");
    if (!f) return;
    fputs(text, f);
    fclose(f);
}

// ---- frame pump & input --------------------------------------------------------

static void frame()
{
    input_inject(g_hold);
    bool draw = g_draw_hold > 0 || (g_frames & 7) == 0;
    if (g_draw_hold > 0) g_draw_hold--;
    main_frame(draw);
    g_frames++;
}

#define WAIT_UNTIL(cond, max) do { for (int _n = 0; !(cond) && _n < (max); _n++) frame(); } while (0)

static bool idle()
{
    return g_automated_event_stack_pos < 0;
}

static void milestone(const char *name)
{
    char text[64];
    snprintf(text, sizeof(text), "%d %s\n", ++g_milestone_seq, name);
    write_text(MILESTONE_FILE, text);
    g_draw_hold = MILESTONE_HOLD;
    while (g_draw_hold > 0) frame();
}

static void abort_case(const char *why);

// One press: down for a frame, then released (CROSS selects a card and SQUARE plays on release).
static void press(unsigned button)
{
    WAIT_UNTIL(idle(), IDLE_TIMEOUT);
    if (!idle()) abort_case("automated event never finished");
    g_hold = button;
    frame();
    g_hold = 0;
    frame();
    frame();
}

#define GS g_game_state

static void abort_case(const char *why)
{
    check(false, "stuck", "%s: menu %d stage %d sub %d zone %d item %d selected %d hand %d hands %d event %d",
          why, menu_is_active(), GS.stage, GS.sub_stage, GS.input_focused_zone, GS.highlighted_item, GS.selected_cards_count,
          GS.hand.card_count, GS.current_hands, g_automated_event_stack_pos);
    longjmp(g_abort, 1);
}

// ---- invariants ------------------------------------------------------------------

static int negative_consumables()
{
    int n = 0;
    for (int i = 0; i < GS.consumables.item_count; i++)
    {
        const struct ConsumableItem *c = &GS.consumables.items[i];
        int edition = c->type == ITEM_TYPE_TAROT ? c->tarot.edition : c->type == ITEM_TYPE_PLANET ? c->planet.edition : c->spectral.edition;
        if (edition == CARD_EDITION_NEGATIVE) n++;
    }
    return n;
}

// Rules every state must keep; logs only failures (plus one PASS per call site).
static void check_invariants(const char *where)
{
    char bad[160] = "";
    int min_wealth = game_util_has_joker_type(JOKER_TYPE_CREDIT_CARD) ? -20 : 0;
    size_t memory = (size_t)g_allocated_graphic_bytes + audio_allocated_bytes();

    if (GS.wealth < min_wealth) snprintf(bad, sizeof(bad), "wealth %d < %d", GS.wealth, min_wealth);
    else if (!isfinite(GS.score) || GS.score < 0) snprintf(bad, sizeof(bad), "score %f", GS.score);
    else if (GS.jokers.joker_count > GS.joker_slots + GS.jokers.negative_count) snprintf(bad, sizeof(bad), "jokers %d > slots %d + neg %d", GS.jokers.joker_count, GS.joker_slots, GS.jokers.negative_count);
    else if (GS.consumables.item_count > GS.consumable_slots + negative_consumables()) snprintf(bad, sizeof(bad), "consumables %d > slots %d", GS.consumables.item_count, GS.consumable_slots);
    else if (GS.full_deck.card_count < 1 || GS.full_deck.card_count > GS.all_cards.card_count || GS.all_cards.card_count > MAX_CARDS) snprintf(bad, sizeof(bad), "deck %d / all %d", GS.full_deck.card_count, GS.all_cards.card_count);
    // hand may exceed the hand size (Incantation adds cards, selling Turtle Bean shrinks it) and the
    // ante may drop to 0 or below (Hieroglyph/Petroglyph), both like vanilla
    else if (GS.hand.card_count > GS.all_cards.card_count) snprintf(bad, sizeof(bad), "hand %d > cards %d", GS.hand.card_count, GS.all_cards.card_count);
    else if (GS.blind < 0 || GS.blind > GAME_BLIND_LARGE + 1) snprintf(bad, sizeof(bad), "ante %d blind %d", GS.ante, GS.blind);
    else if (memory >= MEMORY_BUDGET) snprintf(bad, sizeof(bad), "memory %u >= %u", (unsigned)memory, MEMORY_BUDGET);
    else if (!running()) snprintf(bad, sizeof(bad), "exit requested");

    check(bad[0] == '\0', where, "%s", bad[0] ? bad : "invariants hold");
}

// ---- game helpers ------------------------------------------------------------------

static void start_run(int deck, int stake, const char *seed)
{
    menu_test_close();
    automated_event_clear();
    game_new_run(deck, stake, seed);
    frame();
    WAIT_UNTIL(idle() && GS.stage == GAME_STAGE_BLINDS, IDLE_TIMEOUT);
}

// Planets through the game's own level-up path, so scripted best hands clear blinds.
static void level_hands(int levels)
{
    for (int h = 0; h < GAME_POKER_HAND_COUNT; h++)
    {
        for (int n = 0; n < levels; n++) game_level_up_poker_hand(h);
    }
}

static void focus(int zone)
{
    for (int tries = 0; tries < 12 && GS.input_focused_zone != (typeof(GS.input_focused_zone))zone; tries++)
    {
        switch (GS.input_focused_zone)
        {
            case INPUT_FOCUSED_ZONE_JOKERS:
            case INPUT_FOCUSED_ZONE_CONSUMABLES:
            case INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND:
                press(zone == INPUT_FOCUSED_ZONE_SHOP_REROLL || zone == INPUT_FOCUSED_ZONE_SHOP_VOUCHERS || zone == INPUT_FOCUSED_ZONE_SHOP_BOOSTERS ||
                      GS.input_focused_zone != INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND ? INPUT_BUTTON_DOWN : INPUT_BUTTON_UP);
                break;
            case INPUT_FOCUSED_ZONE_SHOP_REROLL:
                press(zone == INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND ? INPUT_BUTTON_UP : INPUT_BUTTON_DOWN);
                break;
            case INPUT_FOCUSED_ZONE_SHOP_VOUCHERS:
                press(zone == INPUT_FOCUSED_ZONE_SHOP_BOOSTERS ? INPUT_BUTTON_RIGHT : INPUT_BUTTON_UP);
                break;
            case INPUT_FOCUSED_ZONE_SHOP_SINGLES:
                press(INPUT_BUTTON_LEFT);
                break;
            case INPUT_FOCUSED_ZONE_SHOP_BOOSTERS:
            case INPUT_FOCUSED_ZONE_SORT_HAND_RANK:
            case INPUT_FOCUSED_ZONE_SORT_HAND_SUIT:
            case INPUT_FOCUSED_ZONE_HAND_PLAY:
            case INPUT_FOCUSED_ZONE_HAND_DISCARD:
                press(INPUT_BUTTON_UP);
                break;
            case INPUT_FOCUSED_ZONE_HAND:
                press(zone == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS ? INPUT_BUTTON_DOWN : INPUT_BUTTON_UP);
                break;
            case INPUT_FOCUSED_ZONE_DECK:
            case INPUT_FOCUSED_ZONE_RUN_INFO:
                press(INPUT_BUTTON_UP);
                break;
            default:
                return;
        }
    }
}

// Best 5-card (or whole-hand) selection by levelled hand value, keeping forced selections.
static int best_hand(int out[5])
{
    int n = MIN(GS.hand.card_count, 16);
    int k = MIN(n, 5);
    unsigned forced = 0;
    for (int i = 0; i < n; i++)
    {
        if (GS.hand.cards[i]->selected && GS.hand.cards[i]->forced_selection) forced |= 1u << i;
    }
    double best = -1;
    unsigned best_mask = 0;
    for (unsigned mask = 0; mask < (1u << n); mask++)
    {
        if (__builtin_popcount(mask) != k || (mask & forced) != forced) continue;
        struct Card *cards[5];
        int c = 0, scoring[5], scoring_count = 0;
        for (int i = 0; i < n; i++) if (mask & (1u << i)) cards[c++] = GS.hand.cards[i];
        int hand = game_get_selected_poker_hand(cards, c, scoring, &scoring_count);
        double value = hand == GAME_POKER_HAND_NONE ? 0 : (double)GS.poker_hand_base_chips[hand] * GS.poker_hand_base_mult[hand];
        if (value > best) { best = value; best_mask = mask; }
    }
    int count = 0;
    for (int i = 0; i < n; i++) if (best_mask & (1u << i)) out[count++] = i;
    return count;
}

static void select_cards(const int *idx, int n)
{
    focus(INPUT_FOCUSED_ZONE_HAND);
    press(INPUT_BUTTON_CIRCLE);
    for (int k = 0; k < n; k++)
    {
        for (int guard = 0; guard < 20 && GS.highlighted_item < idx[k]; guard++) press(INPUT_BUTTON_RIGHT);
        for (int guard = 0; guard < 20 && GS.highlighted_item > idx[k]; guard++) press(INPUT_BUTTON_LEFT);
        if (idx[k] < GS.hand.card_count && !GS.hand.cards[idx[k]]->selected) press(INPUT_BUTTON_CROSS);
    }
}

static bool in_round()
{
    return GS.stage == GAME_STAGE_INGAME && GS.sub_stage == GAME_SUBSTAGE_INGAME_PICK_HAND;
}

// Blind select -> the round has been dealt.
static bool select_blind()
{
    WAIT_UNTIL(idle() && GS.stage == GAME_STAGE_BLINDS, IDLE_TIMEOUT);
    focus(INPUT_FOCUSED_ZONE_BLIND);
    press(INPUT_BUTTON_CROSS);
    WAIT_UNTIL(idle() && in_round() && GS.hand.card_count > 0, IDLE_TIMEOUT);
    return in_round();
}

static void play_best_hand()
{
    int idx[5];
    int n = best_hand(idx);
    select_cards(idx, n);
    int hands = GS.current_hands;
    press(INPUT_BUTTON_SQUARE);
    WAIT_UNTIL(idle() && (GS.current_hands != hands || !in_round()), IDLE_TIMEOUT);
    if (in_round() && GS.current_hands == hands) abort_case("hand not played");
}

// Plays scripted best hands until the round ends; true when it was won.
static bool play_round()
{
    for (int guard = 0; guard < 30 && in_round() && GS.current_hands > 0 && GS.hand.card_count > 0; guard++)
    {
        play_best_hand();
        check_invariants("hand");
    }
    WAIT_UNTIL(idle() && !in_round(), IDLE_TIMEOUT);
    return GS.stage == GAME_STAGE_INGAME && (GS.sub_stage == GAME_SUBSTAGE_INGAME_WON || GS.sub_stage == GAME_SUBSTAGE_INGAME_WON_END);
}

static bool cash_out()
{
    WAIT_UNTIL(idle() && GS.input_focused_zone == INPUT_FOCUSED_ZONE_CASH_OUT_PANEL, IDLE_TIMEOUT);
    press(INPUT_BUTTON_CROSS);
    WAIT_UNTIL(idle() && GS.stage == GAME_STAGE_SHOP && GS.sub_stage == GAME_SUBSTAGE_SHOP_MAIN, IDLE_TIMEOUT);
    return GS.stage == GAME_STAGE_SHOP;
}

static bool leave_shop()
{
    focus(INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND);
    press(INPUT_BUTTON_CROSS);
    WAIT_UNTIL(idle() && GS.stage == GAME_STAGE_BLINDS, IDLE_TIMEOUT);
    return GS.stage == GAME_STAGE_BLINDS;
}

static bool in_pack()
{
    return GS.stage == GAME_STAGE_SHOP && (GS.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND || GS.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND);
}

// Restocks booster slot 0 with a pack of `type` (test setup) and buys it through the shop UI.
static bool open_pack(int type)
{
    GS.wealth = MAX(GS.wealth, 50);
    GS.shop.boosters[0].booster.type = type;
    GS.shop.boosters[0].booster.size = BOOSTER_PACK_SIZE_NORMAL;
    GS.shop.boosters[0].booster.image = 0;
    if (!GS.shop.boosters[0].available)
    {
        GS.shop.boosters[0].available = true;
        GS.shop.booster_count++;
    }
    if (GS.shop.total_boosters < 1) GS.shop.total_boosters = 1;
    focus(INPUT_FOCUSED_ZONE_SHOP_BOOSTERS);
    for (int guard = 0; guard < 6 && GS.highlighted_item > 0; guard++) press(INPUT_BUTTON_LEFT);
    if (GS.input_focused_zone != INPUT_FOCUSED_ZONE_SHOP_BOOSTERS || GS.highlighted_item != 0) return false;
    press(INPUT_BUTTON_RIGHT_TRIGGER);
    WAIT_UNTIL(idle() && in_pack(), IDLE_TIMEOUT);
    return in_pack() && GS.shop.opened_booster.type == type;
}

static void close_pack()
{
    for (int guard = 0; guard < 8 && in_pack(); guard++)
    {
        if (GS.input_focused_zone != INPUT_FOCUSED_ZONE_HAND) focus(INPUT_FOCUSED_ZONE_BOOSTER_ITEMS);
        press(INPUT_BUTTON_TRIANGLE);
        WAIT_UNTIL(idle(), IDLE_TIMEOUT);
    }
}

// Takes / uses the first pack item (the game skips it when it needs a selection it does not have).
static void use_pack_item()
{
    focus(INPUT_FOCUSED_ZONE_BOOSTER_ITEMS);
    press(INPUT_BUTTON_RIGHT_TRIGGER);
    WAIT_UNTIL(idle(), IDLE_TIMEOUT);
}

// Blind select -> won round -> shop. False (and logged) when the round was lost.
static bool clear_blind(const char *what)
{
    if (!select_blind())
    {
        check(false, what, "blind did not start (stage %d sub %d zone %d)", GS.stage, GS.sub_stage, GS.input_focused_zone);
        return false;
    }
    bool won = play_round();
    if (!won)
    {
        check(false, what, "round lost: ante %d blind %d score %.0f target %.0f", GS.ante, GS.blind, GS.score, game_get_current_blind_score());
        return false;
    }
    if (GS.sub_stage == GAME_SUBSTAGE_INGAME_WON_END) return true;
    if (!cash_out())
    {
        check(false, what, "cash out did not reach the shop (stage %d sub %d)", GS.stage, GS.sub_stage);
        return false;
    }
    return true;
}

// ---- BGM ------------------------------------------------------------------------------

static const char *const g_track_names[] = { "none", "music1", "music2", "music3", "music4", "music5" };

static void check_music(const char *section, enum MusicStage want, float speed)
{
    uint32_t start = sceKernelGetSystemTimeLow();
    while ((audio_get_playing_track() != want || fabsf(audio_get_music_speed() - speed) > 0.01f) &&
           sceKernelGetSystemTimeLow() - start < 10000000u)
    {
        frame();
    }
    enum MusicStage req = audio_get_requested_stage(), play = audio_get_playing_track();
    check(req == want && play == want && fabsf(audio_get_music_speed() - speed) <= 0.01f, section,
          "requested=%s playing=%s speed=%.3f expected=%s@%.2f settle=%ums", g_track_names[req + 1], g_track_names[play + 1],
          audio_get_music_speed(), g_track_names[want + 1], speed, (unsigned)((sceKernelGetSystemTimeLow() - start) / 1000));

    // vanilla runs every track on one timeline: the playhead must be clock mod length (+- one chunk), never a restart
    long long len = audio_get_track_length(want), pos = audio_get_track_position(want), clock = audio_get_music_clock();
    long long expect = len > 0 ? clock % len : -1;
    long long diff = pos >= 0 && len > 0 ? (pos > expect ? pos - expect : expect - pos) : -1;
    if (diff > len / 2) diff = len - diff;                  // across the loop point
    char name[48];
    snprintf(name, sizeof(name), "%s_position", section);
    check(diff >= 0 && diff <= 1024, name, "pos=%lld clock=%lld len=%lld expected=%lld diff=%lld", pos, clock, len, expect, diff);
}

#define SPEED_NORMAL    MIX_BGM_BASE_SPEED
#define SPEED_GAME_OVER (MIX_BGM_BASE_SPEED * 0.5f)

// Vanilla modulate_sound(): pack -> music2 (Celestial music3), shop -> music4, Boss Blind
// (round and its cash-out) -> music5, else music1; Game Over slews the speed to half.
static void case_bgm(int index)
{
    check(g_settings.audio, "audio", "audio setting %s", g_settings.audio ? "on" : "off");
    if (!g_settings.audio) return;

    if (!menu_is_active()) menu_test_close();
    check_music("title", MUSIC_MENU, SPEED_NORMAL);
    milestone("title");
    press(INPUT_BUTTON_CROSS);                              // Play
    if (game_has_save()) press(INPUT_BUTTON_UP);            // cursor starts on Continue when a save exists
    press(INPUT_BUTTON_CROSS);                              // New Run
    check_music("new_run", MUSIC_MENU, SPEED_NORMAL);
    milestone("new_run");
    press(INPUT_BUTTON_CROSS);                              // start
    WAIT_UNTIL(!menu_is_active() && GS.stage == GAME_STAGE_BLINDS, IDLE_TIMEOUT);
    check(!menu_is_active() && GS.stage == GAME_STAGE_BLINDS, "menu_start", "stage %d", GS.stage);

    start_run(0, 0, "BGM00001");                            // fixed seed from here on
    level_hands(40);
    check_music("blind_select", MUSIC_MENU, SPEED_NORMAL);
    milestone("blind_select");
    select_blind();
    check_music("small_round", MUSIC_MENU, SPEED_NORMAL);
    milestone("round");
    if (!play_round()) { check(false, "small_round", "lost"); return; }
    check_music("small_cash_out", MUSIC_MENU, SPEED_NORMAL);
    milestone("cash_out");
    cash_out();
    check_music("shop", MUSIC_SHOP, SPEED_NORMAL);
    milestone("shop");

    static const struct { int type; const char *name; enum MusicStage music; } packs[] = {
        { BOOSTER_PACK_TYPE_STANDARD, "pack_standard", MUSIC_ARCANA },
        { BOOSTER_PACK_TYPE_ARCANA, "pack_arcana", MUSIC_ARCANA },
        { BOOSTER_PACK_TYPE_CELESTIAL, "pack_celestial", MUSIC_CELESTIAL },
        { BOOSTER_PACK_TYPE_BUFFOON, "pack_buffoon", MUSIC_ARCANA },
        { BOOSTER_PACK_TYPE_SPECTRAL, "pack_spectral", MUSIC_ARCANA },
    };
    for (int i = 0; i < 5; i++)
    {
        if (!open_pack(packs[i].type)) { check(false, packs[i].name, "pack did not open (zone %d sub %d)", GS.input_focused_zone, GS.sub_stage); continue; }
        check_music(packs[i].name, packs[i].music, SPEED_NORMAL);
        if (i == 1) milestone("pack");
        close_pack();
        check_music("pack_closed", MUSIC_SHOP, SPEED_NORMAL);
    }

    leave_shop();
    check_music("blind_select_2", MUSIC_MENU, SPEED_NORMAL);
    if (!clear_blind("big_blind")) return;
    leave_shop();
    select_blind();
    check(blind_current_is_boss(&GS), "boss_is_boss", "blind %d", GS.blind);
    check_music("boss_round", MUSIC_BOSS, SPEED_NORMAL);
    if (!play_round()) { check(false, "boss_round", "lost"); return; }
    check_music("boss_cash_out", MUSIC_BOSS, SPEED_NORMAL);
    cash_out();
    check_music("shop_after_boss", MUSIC_SHOP, SPEED_NORMAL);

    // Game Over on a Small Blind: unlevelled single cards cannot reach 300 chips.
    start_run(0, 0, "BGM00002");
    select_blind();
    for (int guard = 0; guard < 10 && in_round() && GS.current_hands > 0; guard++)
    {
        int one = 0;
        select_cards(&one, 1);
        int hands = GS.current_hands;
        press(INPUT_BUTTON_SQUARE);
        WAIT_UNTIL(idle() && (GS.current_hands != hands || !in_round()), IDLE_TIMEOUT);
    }
    WAIT_UNTIL(idle() && !in_round(), IDLE_TIMEOUT);
    check(GS.sub_stage == GAME_SUBSTAGE_INGAME_LOST_END, "game_over_reached", "sub %d score %.0f", GS.sub_stage, GS.score);
    check_music("game_over", MUSIC_MENU, SPEED_GAME_OVER);
    milestone("game_over");
    press(INPUT_BUTTON_CROSS);                              // New Run screen
    check_music("after_game_over", MUSIC_MENU, SPEED_NORMAL);
    menu_test_close();
}

// ---- suites ----------------------------------------------------------------------------

static void give_joker(int type)
{
    game_add_new_joker(type);
    game_set_initial_final_joker_position();
    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, 0, 0, 0, 10);
    WAIT_UNTIL(idle(), IDLE_TIMEOUT);
}

static void case_joker(int type)
{
    char seed[16];
    snprintf(seed, sizeof(seed), "J%03d", type);
    start_run(0, 0, seed);
    select_blind();
    give_joker(type);
    check(GS.jokers.joker_count == 1 && GS.jokers.jokers[0].type == type, "give", "count %d", GS.jokers.joker_count);

    double before = GS.score;
    play_best_hand();
    check(isfinite(GS.score) && GS.score >= before, "score", "score %.0f -> %.0f hand %d", before, GS.score, GS.current_poker_hand);
    check_invariants("after_hand");

    if (!in_round())
    {
        WAIT_UNTIL(idle() && !in_round(), IDLE_TIMEOUT);
        if (GS.sub_stage == GAME_SUBSTAGE_INGAME_WON) cash_out();
    }
    if (GS.jokers.joker_count < 1) { check(true, "sell", "joker consumed itself"); return; }
    int price = game_util_get_joker_sell_price(&GS.jokers.jokers[0]);
    int wealth = GS.wealth, count = GS.jokers.joker_count;
    focus(INPUT_FOCUSED_ZONE_JOKERS);
    for (int guard = 0; guard < 8 && GS.highlighted_item > 0; guard++) press(INPUT_BUTTON_LEFT);
    press(INPUT_BUTTON_LEFT_TRIGGER);
    WAIT_UNTIL(idle(), IDLE_TIMEOUT);
    check(GS.jokers.joker_count == count - 1 && GS.wealth - wealth == price, "sell", "jokers %d->%d wealth %d->%d price %d",
          count, GS.jokers.joker_count, wealth, GS.wealth, price);
    check_invariants("after_sell");
}

static void add_consumable(enum ItemType type, int sub_type)
{
    struct ConsumableItem *item = &GS.consumables.items[GS.consumables.item_count++];
    item->type = type;
    struct DrawObject *draw;
    if (type == ITEM_TYPE_TAROT) { game_init_tarot(&item->tarot, sub_type, CARD_EDITION_BASE); draw = &item->tarot.draw; }
    else if (type == ITEM_TYPE_PLANET) { game_init_planet(&item->planet, sub_type, CARD_EDITION_BASE); draw = &item->planet.draw; }
    else
    {
        item->spectral.type = sub_type;
        item->spectral.edition = CARD_EDITION_BASE;
        item->spectral.sell_bonus = 0;
        draw = &item->spectral.draw;
        game_init_draw_object(draw);
    }
    game_set_object_off_screen(draw);
    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
    WAIT_UNTIL(idle(), IDLE_TIMEOUT);
}

static bool consumable_usable(enum ItemType type, int sub_type)
{
    if (type == ITEM_TYPE_TAROT) return game_util_can_tarot_be_used(sub_type);
    if (type == ITEM_TYPE_SPECTRAL) return game_util_can_spectral_be_used(sub_type);
    return true;
}

// Uses consumable `sub_type` from the consumable slot, selecting 0..3 hand cards until the game allows it.
static void case_consumable(enum ItemType type, int sub_type)
{
    char seed[16];
    snprintf(seed, sizeof(seed), "C%d%02d", (int)type, sub_type);
    start_run(0, 0, seed);
    select_blind();
    give_joker(JOKER_TYPE_JOKER);                           // Wheel of Fortune / Hex / Ankh need a joker
    if (type == ITEM_TYPE_TAROT && sub_type == TAROT_TYPE_FOOL)
    {
        // The Fool copies the last used card: use a Pluto first
        add_consumable(ITEM_TYPE_PLANET, PLANET_TYPE_PLUTO);
        focus(INPUT_FOCUSED_ZONE_JOKERS);
        press(INPUT_BUTTON_RIGHT);
        press(INPUT_BUTTON_RIGHT_TRIGGER);
        WAIT_UNTIL(idle(), IDLE_TIMEOUT);
    }
    add_consumable(type, sub_type);
    int slot = GS.consumables.item_count - 1;

    int picked = -1;
    for (int k = 0; k <= 3 && picked < 0; k++)
    {
        int idx[3] = { 0, 1, 2 };
        select_cards(idx, k);
        if (consumable_usable(type, sub_type)) picked = k;
    }
    check(picked >= 0, "usable", "selected %d", picked);
    if (picked < 0) return;

    int levels = type == ITEM_TYPE_PLANET ? GS.poker_hand_level[g_planet_types[sub_type].poker_hand] : 0;
    int count = GS.consumables.item_count;
    focus(INPUT_FOCUSED_ZONE_JOKERS);
    press(INPUT_BUTTON_RIGHT);                              // past the only joker into the consumables
    for (int guard = 0; guard < 8 && GS.input_focused_zone == INPUT_FOCUSED_ZONE_CONSUMABLES && GS.highlighted_item < slot; guard++) press(INPUT_BUTTON_RIGHT);
    check(GS.input_focused_zone == INPUT_FOCUSED_ZONE_CONSUMABLES && GS.highlighted_item == slot, "focus", "zone %d item %d", GS.input_focused_zone, GS.highlighted_item);
    press(INPUT_BUTTON_RIGHT_TRIGGER);
    WAIT_UNTIL(idle(), IDLE_TIMEOUT);
    frame();
    WAIT_UNTIL(idle(), IDLE_TIMEOUT);

    bool used = GS.consumables.item_count < count || GS.last_used_consumable_item_type == (int)type;
    if (type == ITEM_TYPE_TAROT && sub_type == TAROT_TYPE_FOOL)      // replaced by a copy of the Pluto used before
        used = GS.consumables.items[slot].type == ITEM_TYPE_PLANET && GS.consumables.items[slot].planet.type == PLANET_TYPE_PLUTO;
    if (type == ITEM_TYPE_PLANET) used = used && GS.poker_hand_level[g_planet_types[sub_type].poker_hand] == levels + 1;
    check(used, "use", "consumables %d->%d last %d/%d", count, GS.consumables.item_count, GS.last_used_consumable_item_type, GS.last_used_consumable_tarot_planet_type);
    check_invariants("after_use");
    if (in_round()) play_best_hand();
    check_invariants("after_hand");
}

static void case_tarot(int i) { case_consumable(ITEM_TYPE_TAROT, i); }
static void case_planet(int i) { case_consumable(ITEM_TYPE_PLANET, i); }
static void case_spectral(int i) { case_consumable(ITEM_TYPE_SPECTRAL, i); }

static void case_voucher(int type)
{
    char seed[16];
    snprintf(seed, sizeof(seed), "V%02d", type);
    start_run(0, 0, seed);
    level_hands(20);
    if (!clear_blind("small")) return;
    if (g_voucher_defs[type].prereq >= 0) voucher_redeem(&GS, g_voucher_defs[type].prereq);
    check(GS.shop.voucher_count > 0, "stocked", "vouchers in shop %d", GS.shop.voucher_count);
    if (GS.shop.voucher_count < 1) return;
    GS.shop.vouchers[0].type = type;
    GS.shop.vouchers[0].available = true;
    GS.wealth = 50;
    int price = voucher_buy_price(&GS);
    focus(INPUT_FOCUSED_ZONE_SHOP_VOUCHERS);
    for (int guard = 0; guard < 6 && GS.highlighted_item > 0; guard++) press(INPUT_BUTTON_LEFT);
    press(INPUT_BUTTON_CROSS);
    WAIT_UNTIL(idle(), IDLE_TIMEOUT);
    check(voucher_is_owned(&GS, type) && GS.wealth == 50 - price, "redeem", "owned %d wealth %d price %d", voucher_is_owned(&GS, type), GS.wealth, price);
    check_invariants("after_redeem");
    // the voucher's effect must survive the next round
    if (leave_shop() && clear_blind("next_round")) check_invariants("next_shop");
}

static void case_tag(int type)
{
    char seed[16];
    snprintf(seed, sizeof(seed), "T%02d", type);
    start_run(0, 0, seed);
    level_hands(20);
    GS.blind_tags[0].type = type;
    focus(INPUT_FOCUSED_ZONE_BLIND);
    press(INPUT_BUTTON_TRIANGLE);
    WAIT_UNTIL(idle(), IDLE_TIMEOUT);
    check(GS.skips == 1 && GS.blind == GAME_BLIND_LARGE, "skip", "skips %d blind %d", GS.skips, GS.blind);
    for (int guard = 0; guard < 6 && in_pack(); guard++)
    {
        use_pack_item();
        close_pack();
    }
    WAIT_UNTIL(idle() && GS.stage == GAME_STAGE_BLINDS, IDLE_TIMEOUT);
    check_invariants("after_skip");
    if (clear_blind("big")) check_invariants("shop");
}

static int g_boss_types[GAME_BLIND_TYPE_COUNT];
static int g_boss_count;

static void case_boss(int i)
{
    int type = g_boss_types[i];
    char seed[16];
    snprintf(seed, sizeof(seed), "B%02d", type);
    snprintf(g_case_name, sizeof(g_case_name), "%s", g_blind_types[type].name);
    start_run(0, 0, seed);
    level_hands(40);
    if (!clear_blind("small") || !leave_shop() || !clear_blind("big") || !leave_shop()) return;
    GS.current_blinds[2] = g_blind_types[type];
    if (!select_blind()) { check(false, "start", "boss did not start"); return; }
    check(blind_current_is_boss(&GS) && GS.current_blinds[2].type == type, "forced", "type %d", GS.current_blinds[2].type);
    bool won = play_round();
    check(won, "round", "won %d score %.0f target %.0f", won, GS.score, game_get_current_blind_score());
    if (won) check(cash_out(), "cash_out", "stage %d", GS.stage);
    check_invariants("after");
}

// Deck x stake: three antes of blind select -> scripted hands -> cash-out -> shop (buy, reroll, pack).
static int g_run_antes = 3;

static void shop_actions(int pack_type)
{
    // buy the first affordable single
    for (int i = 0; i < GS.shop.total_items; i++)
    {
        if (!GS.shop.items[i].available || !game_util_can_buy(game_util_get_shop_item_buy_price(i))) continue;
        focus(INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND);
        press(INPUT_BUTTON_RIGHT);
        for (int guard = 0; guard < 8 && GS.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_SINGLES && GS.highlighted_item < i; guard++) press(INPUT_BUTTON_RIGHT);
        if (GS.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_SINGLES) press(INPUT_BUTTON_RIGHT_TRIGGER);
        WAIT_UNTIL(idle(), IDLE_TIMEOUT);
        check_invariants("buy");
        break;
    }
    if (game_util_can_buy(game_util_get_reroll_cost()))
    {
        focus(INPUT_FOCUSED_ZONE_SHOP_REROLL);
        int rerolls = GS.stats.times_rerolled;
        press(INPUT_BUTTON_CROSS);
        WAIT_UNTIL(idle(), IDLE_TIMEOUT);
        check(GS.stats.times_rerolled == rerolls + 1, "reroll", "rerolls %d->%d", rerolls, GS.stats.times_rerolled);
    }
    if (open_pack(pack_type))
    {
        use_pack_item();
        close_pack();
    }
    check(!in_pack() && GS.stage == GAME_STAGE_SHOP, "pack", "type %d stage %d sub %d", pack_type, GS.stage, GS.sub_stage);
    check_invariants("shop");
}

static void case_run(int i)
{
    int deck = i / STAKE_COUNT, stake = i % STAKE_COUNT;
    char seed[16];
    snprintf(seed, sizeof(seed), "R%03d", i);
    snprintf(g_case_name, sizeof(g_case_name), "deck%02d_stake%d", deck, stake);
    start_run(deck, stake, seed);
    check(GS.selected_deck == deck && GS.selected_stake == stake, "new_run", "deck %d stake %d", GS.selected_deck, GS.selected_stake);
    level_hands(60);
    check_invariants("start");
    for (int round = 0; round < g_run_antes * 3; round++)
    {
        if (!clear_blind("round")) return;
        if (GS.sub_stage == GAME_SUBSTAGE_INGAME_WON_END) break;
        shop_actions((i + round) % BOOSTER_PACK_TYPE_COUNT);
        if (!leave_shop()) { check(false, "leave_shop", "stage %d", GS.stage); return; }
        check_invariants("blind_select");
    }
    check(GS.ante == g_run_antes + 1, "antes", "reached ante %d", GS.ante);
}

// Save at each checkpoint, continue, and compare what the player can see.
struct Observed
{
    int stage, sub_stage, ante, blind, wealth, jokers, consumables, deck, hand, hands, discards;
    int levels[GAME_POKER_HAND_COUNT];
    int hand_cards[16];
    int shop_items[MAX_ITEM_TYPES];
};

static void observe(struct Observed *o)
{
    memset(o, 0, sizeof(*o));
    o->stage = GS.stage; o->sub_stage = GS.sub_stage; o->ante = GS.ante; o->blind = GS.blind; o->wealth = GS.wealth;
    o->jokers = GS.jokers.joker_count; o->consumables = GS.consumables.item_count; o->deck = GS.full_deck.card_count;
    o->hand = GS.hand.card_count; o->hands = GS.current_hands; o->discards = GS.current_discards;
    memcpy(o->levels, GS.poker_hand_level, sizeof(o->levels));
    if (GS.stage != GAME_STAGE_INGAME) o->hand = 0;                     // leftovers of the last round are not shown
    for (int i = 0; i < o->hand && i < 16; i++) o->hand_cards[i] = GS.hand.cards[i]->rank * 4 + GS.hand.cards[i]->suit + 1;
    if (GS.stage == GAME_STAGE_SHOP)
    {
        for (int i = 0; i < GS.shop.total_items && i < MAX_ITEM_TYPES; i++) o->shop_items[i] = GS.shop.items[i].type * 1000 + GS.shop.items[i].info.joker.type + 1;
    }
}

static void save_round_trip(const char *where)
{
    struct Observed before, after;
    WAIT_UNTIL(idle(), IDLE_TIMEOUT);
    observe(&before);
    bool loaded = game_continue_run();
    frame();
    WAIT_UNTIL(idle(), IDLE_TIMEOUT);
    observe(&after);
    const int *b = (const int *)&before, *a = (const int *)&after;
    int first = -1;
    for (int k = 0; k < (int)(sizeof(before) / sizeof(int)) && first < 0; k++) if (a[k] != b[k]) first = k;
    check(loaded && first < 0, where, "loaded %d first differing field %d (%d vs %d) stage %d ante %d wealth %d hand %d deck %d",
          loaded, first, first >= 0 ? b[first] : 0, first >= 0 ? a[first] : 0, before.stage, before.ante, before.wealth, before.hand, before.deck);
}

static void case_save(int i)
{
    char seed[16];
    snprintf(seed, sizeof(seed), "S%d", i);
    start_run(i, i, seed);
    level_hands(40);
    game_save_checkpoint();                                 // the levels came after the new-run save
    save_round_trip("blind_select");
    select_blind();
    save_round_trip("round_start");
    if (!play_round() || !cash_out()) { check(false, "shop", "did not reach the shop"); return; }
    save_round_trip("shop");
    leave_shop();
    save_round_trip("blind_select_2");
}

// Title -> New Run -> pause -> Options (every row changes and persists) -> Main Menu -> Continue.
static void case_menu(int index)
{
    start_run(0, 0, "MENU0001");
    WAIT_UNTIL(idle(), IDLE_TIMEOUT);
    press(INPUT_BUTTON_START);
    check(menu_is_active(), "pause", "menu %d", menu_is_active());
    press(INPUT_BUTTON_DOWN);
    press(INPUT_BUTTON_DOWN);
    press(INPUT_BUTTON_CROSS);                              // Options
    milestone("options");

    struct Settings saved = g_settings;
    int music = audio_get_music_volume(), sfx = audio_get_sfx_volume();
    // rows: speed, music, sfx, motion, contrast, overclock, unlock all
    press(INPUT_BUTTON_LEFT);
    check(g_settings.speed == MAX(saved.speed - 1, 1) || saved.speed == 1, "speed", "%d -> %d", saved.speed, g_settings.speed);
    press(INPUT_BUTTON_DOWN); press(INPUT_BUTTON_LEFT);
    check(audio_get_music_volume() == MAX(music - 1, 0), "music_volume", "%d -> %d", music, audio_get_music_volume());
    press(INPUT_BUTTON_DOWN); press(INPUT_BUTTON_LEFT);
    check(audio_get_sfx_volume() == MAX(sfx - 1, 0), "sfx_volume", "%d -> %d", sfx, audio_get_sfx_volume());
    press(INPUT_BUTTON_DOWN); press(INPUT_BUTTON_CROSS);
    check(g_settings.move_cards != saved.move_cards, "card_motion", "%d", g_settings.move_cards);
    press(INPUT_BUTTON_DOWN); press(INPUT_BUTTON_CROSS);
    check(g_settings.high_contrast != saved.high_contrast, "high_contrast", "%d", g_settings.high_contrast);
    press(INPUT_BUTTON_DOWN); press(INPUT_BUTTON_CROSS);
    check(g_settings.overclock != saved.overclock, "overclock", "%d", g_settings.overclock);
    press(INPUT_BUTTON_DOWN); press(INPUT_BUTTON_CROSS);
    check(g_settings.unlock_all != saved.unlock_all, "unlock_all", "%d", g_settings.unlock_all);
    struct Settings changed = g_settings;
    int changed_music = audio_get_music_volume(), changed_sfx = audio_get_sfx_volume();
    press(INPUT_BUTTON_CIRCLE);                             // leave: writes settings.ini

    // persisted: reload settings.ini through the game's own loader and compare
    g_settings = saved;
    game_init_load_file_values();
    check(g_settings.speed == changed.speed && g_settings.move_cards == changed.move_cards && g_settings.high_contrast == changed.high_contrast &&
          g_settings.overclock == changed.overclock && g_settings.unlock_all == changed.unlock_all, "persist", "speed %d motion %d contrast %d oc %d unlock %d",
          g_settings.speed, g_settings.move_cards, g_settings.high_contrast, g_settings.overclock, g_settings.unlock_all);
    char line[64];
    int music_saved = -1, sfx_saved = -1;
    FILE *f = fopen("settings.ini", "r");
    while (f && fgets(line, sizeof(line), f))
    {
        sscanf(line, "music_volume = %d", &music_saved);
        sscanf(line, "sfx_volume = %d", &sfx_saved);
    }
    if (f) fclose(f);
    check(music_saved == changed_music && sfx_saved == changed_sfx, "persist_volume", "music %d sfx %d", music_saved, sfx_saved);

    // put every option back through the same screen (Overclock re-applies the clock), then persist
    press(INPUT_BUTTON_DOWN); press(INPUT_BUTTON_DOWN); press(INPUT_BUTTON_CROSS);
    press(INPUT_BUTTON_RIGHT);
    press(INPUT_BUTTON_DOWN); press(INPUT_BUTTON_RIGHT);
    press(INPUT_BUTTON_DOWN); press(INPUT_BUTTON_RIGHT);
    for (int row = 0; row < 4; row++) { press(INPUT_BUTTON_DOWN); press(INPUT_BUTTON_CROSS); }
    press(INPUT_BUTTON_CIRCLE);
    check(g_settings.speed == saved.speed && g_settings.move_cards == saved.move_cards && g_settings.high_contrast == saved.high_contrast &&
          g_settings.overclock == saved.overclock && g_settings.unlock_all == saved.unlock_all &&
          audio_get_music_volume() == music && audio_get_sfx_volume() == sfx, "restore", "speed %d music %d sfx %d oc %d",
          g_settings.speed, audio_get_music_volume(), audio_get_sfx_volume(), g_settings.overclock);
    check(menu_is_active(), "back_to_pause", "menu %d", menu_is_active());

    int ante = GS.ante, wealth = GS.wealth;
    press(INPUT_BUTTON_DOWN); press(INPUT_BUTTON_DOWN); press(INPUT_BUTTON_DOWN);
    press(INPUT_BUTTON_CROSS);                              // Main Menu (saves at blind select)
    check(game_has_save(), "main_menu_saves", "has save %d", game_has_save());
    press(INPUT_BUTTON_CROSS);                              // Play
    press(INPUT_BUTTON_CROSS);                              // Continue (cursor starts there)
    WAIT_UNTIL(!menu_is_active(), IDLE_TIMEOUT);
    WAIT_UNTIL(idle(), IDLE_TIMEOUT);
    check(!menu_is_active() && GS.stage == GAME_STAGE_BLINDS && GS.ante == ante && GS.wealth == wealth, "continue",
          "menu %d stage %d ante %d wealth %d", menu_is_active(), GS.stage, GS.ante, GS.wealth);
}

// Win at ante 8, take Endless, check ante 9+ targets.
static void case_win(int index)
{
    start_run(0, 0, "WIN00001");
    level_hands(400);
    for (int round = 0; round < 24; round++)
    {
        if (!clear_blind("round")) return;
        if (GS.sub_stage == GAME_SUBSTAGE_INGAME_WON_END) break;
        if (!leave_shop()) return;
    }
    WAIT_UNTIL(idle(), IDLE_TIMEOUT);
    check(GS.sub_stage == GAME_SUBSTAGE_INGAME_WON_END && GS.ante == 8, "you_win", "ante %d sub %d", GS.ante, GS.sub_stage);
    if (g_settings.audio) check_music("you_win", MUSIC_BOSS, SPEED_NORMAL);   // vanilla: the defeated boss is still G.GAME.blind
    milestone("you_win");
    press(INPUT_BUTTON_CIRCLE);                             // Endless Mode
    WAIT_UNTIL(idle() && GS.input_focused_zone == INPUT_FOCUSED_ZONE_CASH_OUT_PANEL, IDLE_TIMEOUT);
    check(GS.endless, "endless", "endless %d", GS.endless);
    cash_out();
    leave_shop();
    check(GS.ante == 9, "ante9", "ante %d", GS.ante);
    // vanilla get_blind_amount (balatro_src misc_functions.lua): ante-8 base per scaling, then
    // floor(a * (1.6 + (0.75 c)^(1 + 0.2 c))^c) rounded down to two significant digits
    static const double ante8[3] = { 50000, 100000, 200000 };
    double a = ante8[CLAMP(GS.ante_score_scaling, 0, 2)], amount = floor(a * pow(1.6 + pow(0.75, 1.2), 1.0));
    amount -= fmod(amount, pow(10.0, floor(log10(amount) - 1.0)));
    check(fabs(game_get_ante_base_score() - amount) < 0.5, "ante9_target", "port %.0f vanilla %.0f (scaling %d)", game_get_ante_base_score(), amount, GS.ante_score_scaling + 1);
    if (clear_blind("ante9_small")) check_invariants("ante9");
}

// Random but valid pad input with a fixed seed; invariants after every step.
static void case_stress(int index)
{
    static const unsigned buttons[] = {
        INPUT_BUTTON_LEFT, INPUT_BUTTON_RIGHT, INPUT_BUTTON_UP, INPUT_BUTTON_DOWN, INPUT_BUTTON_CROSS, INPUT_BUTTON_CROSS,
        INPUT_BUTTON_CIRCLE, INPUT_BUTTON_SQUARE, INPUT_BUTTON_TRIANGLE, INPUT_BUTTON_LEFT_TRIGGER, INPUT_BUTTON_RIGHT_TRIGGER
    };
    char seed[16];
    snprintf(seed, sizeof(seed), "X%03d", index);
    start_run(index % DECK_TYPE_COUNT, 0, seed);
    level_hands(20);
    uint32_t x = 0x9E3779B9u * (index + 1);
    int failures = 0;
    for (int step = 0; step < STRESS_STEPS && failures == 0; step++)
    {
        x = x * 1664525u + 1013904223u;
        if (menu_is_active()) press(INPUT_BUTTON_CROSS);    // Game Over / You Win -> New Run screen -> start
        else press(buttons[(x >> 16) % (sizeof(buttons) / sizeof(buttons[0]))]);
        WAIT_UNTIL(idle(), IDLE_TIMEOUT);
        if (!idle()) { check(false, "idle", "step %d stuck in automated event", step); failures++; }
        int fails = g_fail;
        if (!menu_is_active()) check_invariants("step");
        failures += g_fail - fails;
    }
}

// ---- driver ------------------------------------------------------------------------------

struct Case
{
    const char *suite;
    int count;
    void (*run)(int);
};

static void read_config(int *shard, int *shards)
{
    char key[128], value[128];
    if (!ini_open("settings.ini")) return;
    enum IniTokenType token;
    do
    {
        token = ini_read_token(key, sizeof(key));
        if (token != INI_TOKEN_KEY) continue;
        if (ini_read_token(value, sizeof(value)) != INI_TOKEN_VALUE) continue;
        if (!strcmp(key, "selftest_shard")) *shard = atoi(value);
        else if (!strcmp(key, "selftest_shards")) *shards = atoi(value);
        else if (!strcmp(key, "selftest_antes")) g_run_antes = CLAMP(atoi(value), 1, 8);
    } while (token != INI_TOKEN_EOF && token != INI_TOKEN_ERROR);
    ini_close();
}

void selftest_run()
{
    int shard = 0, shards = 1;
    read_config(&shard, &shards);
    shards = MAX(shards, 1);
    shard = CLAMP(shard, 0, shards - 1);

    for (int t = 0; t < GAME_BLIND_TYPE_COUNT; t++)
    {
        if (g_blind_types[t].boss) g_boss_types[g_boss_count++] = t;
    }

    const struct Case cases[] = {
        { "bgm", 1, case_bgm },             // first: it starts from the title screen
        { "menu", 1, case_menu },
        { "win", 1, case_win },
        { "joker", JOKER_TYPE_COUNT, case_joker },
        { "tarot", TAROT_TYPE_COUNT, case_tarot },
        { "planet", PLANET_TYPE_COUNT, case_planet },
        { "spectral", SPECTRAL_TYPE_COUNT, case_spectral },
        { "voucher", VOUCHER_TYPE_COUNT, case_voucher },
        { "tag", TAG_TYPE_COUNT, case_tag },
        { "boss", g_boss_count, case_boss },
        { "save", 4, case_save },
        { "run", DECK_TYPE_COUNT * STAKE_COUNT, case_run },
        { "stress", 8, case_stress },
    };

    g_log = fopen(LOG_FILE, "w");
    FILE *timing = fopen(TIMING_FILE, "w");
    if (!g_log || !timing) return;
    uint32_t start = sceKernelGetSystemTimeLow();
    int index = 0, ran = 0;
    for (size_t c = 0; c < sizeof(cases) / sizeof(cases[0]); c++)
    {
        for (int i = 0; i < cases[c].count; i++, index++)
        {
            if (index % shards != shard || !running()) continue;
            g_case_suite = cases[c].suite;
            snprintf(g_case_name, sizeof(g_case_name), "%d", i);
            char progress[96];
            snprintf(progress, sizeof(progress), "%s %d frame %u\n", cases[c].suite, i, g_frames);
            write_text(PROGRESS_FILE, progress);
            uint32_t case_start = sceKernelGetSystemTimeLow();
            unsigned case_frames = g_frames;
            if (setjmp(g_abort) == 0) cases[c].run(i);
            else
            {
                g_hold = 0;
                automated_event_clear();
            }
            ran++;
            fprintf(timing, "%s %d frames %u ms %u\n", cases[c].suite, i, g_frames - case_frames,
                    (unsigned)((sceKernelGetSystemTimeLow() - case_start) / 1000));
            fflush(timing);
        }
    }

    unsigned seconds = (sceKernelGetSystemTimeLow() - start) / 1000000u;
    char done[160];
    snprintf(done, sizeof(done), "shard %d/%d cases %d pass %d fail %d frames %u seconds %u fps %u\n", shard, shards, ran, g_pass, g_fail,
             g_frames, seconds, seconds ? g_frames / seconds : 0);
    fclose(g_log);
    fclose(timing);
    write_text(DONE_FILE, done);
}
