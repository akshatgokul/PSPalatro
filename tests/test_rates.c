// tests/test_rates.c — RT18 rate audit (10,000-draw statistical tests against
// balatro_src), Double Tag counter state tests, and 8 Ball / popup verification.
// Pure portable C99 (no PSP headers), so tools/run_all.py compiles it with
// -Wall -Wextra -std=c99 cleanly.

#include "tests.h"
#include "core/state.h"
#include "core/rng.h"
#include "core/vouchers.h"
#include "core/stakes.h"
#include "core/tags.h"
#include "core/jokers.h"
#include "core/decks.h"

#include <stdlib.h>
#include <string.h>

// Engine functions linked into the host test binary (from game.c, game_util.c,
// automated_events.c, entity_event.c).
void game_init_logic(void);
void game_start_ingame(void);
void game_add_joker(struct Joker *joker);
struct Card *game_set_new_card(void);
void game_add_card_to_full_deck(struct Card *card);
void game_add_card_to_hand(struct Card *card);
int game_util_get_new_joker_type(int excluded_joker_types[], int excluded_joker_types_count, bool only_commons);
bool game_util_chance_occurs(int num, int den);
void game_util_get_new_booster_pack(int *type, int *size);
void automated_event_set(int event_id, int num_params, ...);
bool automated_event_run(void);
// Used by test_rates_popup_ring; these only live in src/global.h (values must match it).
void game_remove_joker(int index);
int event_add_show_text(int card_index, int card_location, int text_type, const char *text, int duration);
int event_add_show_text_joker(int joker_index, int text_type, const char *text, int duration);
#define SCORE_NUMBER_TEXT_RED             14
#define SCORE_NUMBER_TEXT_BLUE            16
#define EVENT_CARD_LOCATION_CONSUMABLES   4
#define CARD_WIDTH                        48
void automated_event_clear(void);
void event_init(void);
void event_run(void);
extern int g_automated_event_stack_pos;

// Must match AUTOMATED_EVENT_* in src/global.h
#define RT18_EVENT_SCORE      1
#define RT18_EVENT_USE_TAROT 12

// Must match extended SCORE_NUMBER_TEXT_* in src/automated_events.c and src/draw.c
#define RT18_POPUP_FILTER   10
#define RT18_POPUP_TAROT    11
#define RT18_POPUP_RED      14
#define RT18_POPUP_BLUE     16

#define STAT_DRAWS 10000

static void rates_fresh_run(const char *seed)
{
    memset(&g_settings, 0, sizeof(g_settings));
    strncpy(g_settings.seed, seed, sizeof(g_settings.seed) - 1);
    g_settings.hand_size = 8;
    g_settings.hands = 4;
    g_settings.discards = 3;
    g_settings.wealth = 4;
    g_settings.joker_slots = 5;
    g_settings.consumable_slots = 2;
    g_settings.shop_item_slots = 2;
    g_settings.shop_booster_slots = 2;
    g_settings.speed = 4;
    g_settings.deck = DECK_RED;
    g_settings.stake = STAKE_WHITE;
    game_init_logic();
    game_start_ingame();
    automated_event_clear();
    event_init();
    g_game_state.hand.card_count = 0;
    g_game_state.full_deck.card_count = 0;
    g_game_state.jokers.joker_count = 0;
    g_game_state.jokers.negative_count = 0;
    g_game_state.consumables.item_count = 0;
    memset(&g_game_state.score_number, 0, sizeof(g_game_state.score_number));
}

// True when any popup slot currently shows `text` (type -1 = any type)
static bool rates_popup_shown(const char *text, int type)
{
    for (int i = 0; i < SCORE_POPUP_COUNT; i++)
    {
        if (g_game_state.score_number[i].show_score_number &&
            (type < 0 || g_game_state.score_number[i].score_number_type == type) &&
            strcmp(g_game_state.score_number[i].text, text) == 0)
        {
            return true;
        }
    }
    return false;
}

static void rates_add_joker(int type)
{
    struct Joker j;
    memset(&j, 0, sizeof(j));
    j.type = (uint8_t)type;
    j.edition = CARD_EDITION_BASE;
    game_add_joker(&j);
}

static struct Card *rates_add_hand_card(int rank, int suit, int enhancement, bool selected)
{
    struct Card *c = game_set_new_card();
    memset(c, 0, sizeof(*c));
    c->rank = (uint8_t)rank;
    c->suit = (uint8_t)suit;
    c->enhancement = (uint8_t)enhancement;
    c->edition = CARD_EDITION_BASE;
    c->selected = selected;
    game_add_card_to_full_deck(c);
    game_add_card_to_hand(c);
    return c;
}

// ---------------------------------------------------------------------------
// 1. Joker rarity weights (balatro_src/functions/common_events.lua:1965-1966)
//    Real: Common 70%, Uncommon 25%, Rare 5%.
//    Port: src/game_util.c:342-344, src/global.h:500-502.
// ---------------------------------------------------------------------------
static void test_rate_joker_rarity(void)
{
    TEST_CASE();
    rates_fresh_run("RT18RAR");
    rng_set_seed("RT18RAR");

    int counts[4] = { 0, 0, 0, 0 };
    for (int i = 0; i < STAT_DRAWS; i++)
    {
        int jtype = game_util_get_new_joker_type(NULL, 0, false);
        int rar = g_joker_types[jtype].rarity;
        if (rar >= 0 && rar < 4) counts[rar]++;
    }

    double p_common = (double)counts[JOKER_RARITY_COMMON] / STAT_DRAWS;
    double p_uncommon = (double)counts[JOKER_RARITY_UNCOMMON] / STAT_DRAWS;
    double p_rare = (double)counts[JOKER_RARITY_RARE] / STAT_DRAWS;

    // Tolerance: +/- 0.020 for Common/Uncommon (~4.3 SE), +/- 0.015 for Rare (~6.8 SE)
    TEST_ASSERT_EQ_DBL(p_common, 0.70, 0.020);
    TEST_ASSERT_EQ_DBL(p_uncommon, 0.25, 0.020);
    TEST_ASSERT_EQ_DBL(p_rare, 0.05, 0.015);
    TEST_ASSERT_EQ_INT(counts[JOKER_RARITY_LEGENDARY], 0);
}

// ---------------------------------------------------------------------------
// 2. Shop card type weights (balatro_src/game.lua:1849-1853, 599-620;
//    back.lua:207; functions/UI_definitions.lua:765-774)
//    Base: Joker 20, Tarot 4, Planet 4, PlayingCard 0, Spectral 0 (total 28)
//    Tarot Merchant: Tarot 9.6 (total 33.6); Tarot Tycoon: Tarot 32 (total 56)
//    Planet Merchant: Planet 9.6 (total 33.6); Magic Trick: Card 4 (total 32)
//    Ghost Deck: Spectral 2 (total 30)
// ---------------------------------------------------------------------------
static void test_rate_shop_card_types(void)
{
    struct GameState st;

    // Base shop
    TEST_CASE();
    memset(&st, 0, sizeof(st));
    rng_set_seed("RT18SHP1");
    int c_base[5] = { 0 };
    for (int i = 0; i < STAT_DRAWS; i++) c_base[voucher_roll_shop_item_type(&st, 0.0)]++;
    // Tolerance: +/- 0.020 (~4.4 SE at p=0.5)
    TEST_ASSERT_EQ_DBL((double)c_base[ITEM_TYPE_JOKER] / STAT_DRAWS, 20.0 / 28.0, 0.020);
    TEST_ASSERT_EQ_DBL((double)c_base[ITEM_TYPE_TAROT] / STAT_DRAWS, 4.0 / 28.0, 0.020);
    TEST_ASSERT_EQ_DBL((double)c_base[ITEM_TYPE_PLANET] / STAT_DRAWS, 4.0 / 28.0, 0.020);
    TEST_ASSERT_EQ_INT(c_base[ITEM_TYPE_CARD], 0);
    TEST_ASSERT_EQ_INT(c_base[ITEM_TYPE_SPECTRAL], 0);

    // Tarot Merchant (tarot_rate = 9.6, total = 33.6)
    TEST_CASE();
    memset(&st, 0, sizeof(st));
    st.vouchers_owned[VOUCHER_TAROT_MERCHANT] = true;
    rng_set_seed("RT18SHP2");
    int c_tm[5] = { 0 };
    for (int i = 0; i < STAT_DRAWS; i++) c_tm[voucher_roll_shop_item_type(&st, 0.0)]++;
    TEST_ASSERT_EQ_DBL((double)c_tm[ITEM_TYPE_JOKER] / STAT_DRAWS, 20.0 / 33.6, 0.020);
    TEST_ASSERT_EQ_DBL((double)c_tm[ITEM_TYPE_TAROT] / STAT_DRAWS, 9.6 / 33.6, 0.020);
    TEST_ASSERT_EQ_DBL((double)c_tm[ITEM_TYPE_PLANET] / STAT_DRAWS, 4.0 / 33.6, 0.020);

    // Tarot Tycoon (tarot_rate = 32.0, total = 56.0)
    TEST_CASE();
    st.vouchers_owned[VOUCHER_TAROT_TYCOON] = true;
    rng_set_seed("RT18SHP3");
    int c_tt[5] = { 0 };
    for (int i = 0; i < STAT_DRAWS; i++) c_tt[voucher_roll_shop_item_type(&st, 0.0)]++;
    TEST_ASSERT_EQ_DBL((double)c_tt[ITEM_TYPE_JOKER] / STAT_DRAWS, 20.0 / 56.0, 0.020);
    TEST_ASSERT_EQ_DBL((double)c_tt[ITEM_TYPE_TAROT] / STAT_DRAWS, 32.0 / 56.0, 0.020);
    TEST_ASSERT_EQ_DBL((double)c_tt[ITEM_TYPE_PLANET] / STAT_DRAWS, 4.0 / 56.0, 0.020);

    // Planet Merchant + Magic Trick + Ghost Deck (20 + 4 + 9.6 + 4 + 2 = 39.6)
    TEST_CASE();
    memset(&st, 0, sizeof(st));
    st.selected_deck = DECK_GHOST;
    st.vouchers_owned[VOUCHER_PLANET_MERCHANT] = true;
    st.vouchers_owned[VOUCHER_MAGIC_TRICK] = true;
    rng_set_seed("RT18SHP4");
    int c_mix[5] = { 0 };
    double spec = deck_spectral_rate(&st);
    for (int i = 0; i < STAT_DRAWS; i++) c_mix[voucher_roll_shop_item_type(&st, spec)]++;
    TEST_ASSERT_EQ_DBL((double)c_mix[ITEM_TYPE_JOKER] / STAT_DRAWS, 20.0 / 39.6, 0.020);
    TEST_ASSERT_EQ_DBL((double)c_mix[ITEM_TYPE_TAROT] / STAT_DRAWS, 4.0 / 39.6, 0.020);
    TEST_ASSERT_EQ_DBL((double)c_mix[ITEM_TYPE_PLANET] / STAT_DRAWS, 9.6 / 39.6, 0.020);
    TEST_ASSERT_EQ_DBL((double)c_mix[ITEM_TYPE_CARD] / STAT_DRAWS, 4.0 / 39.6, 0.020);
    TEST_ASSERT_EQ_DBL((double)c_mix[ITEM_TYPE_SPECTRAL] / STAT_DRAWS, 2.0 / 39.6, 0.015);

    // Booster pack category weights (game.lua:664-695 vs src/game.c:407-414; total = 22.42)
    TEST_CASE();
    rates_fresh_run("RT18PACK");
    rng_set_seed("RT18PACK");
    int c_pack[BOOSTER_PACK_TYPE_COUNT] = { 0 };
    for (int i = 0; i < STAT_DRAWS; i++)
    {
        int t = 0, sz = 0;
        game_util_get_new_booster_pack(&t, &sz);
        if (t >= 0 && t < BOOSTER_PACK_TYPE_COUNT) c_pack[t]++;
    }
    TEST_ASSERT_EQ_DBL((double)c_pack[BOOSTER_PACK_TYPE_STANDARD] / STAT_DRAWS, 6.5 / 22.42, 0.020);
    TEST_ASSERT_EQ_DBL((double)c_pack[BOOSTER_PACK_TYPE_ARCANA] / STAT_DRAWS, 6.5 / 22.42, 0.020);
    TEST_ASSERT_EQ_DBL((double)c_pack[BOOSTER_PACK_TYPE_CELESTIAL] / STAT_DRAWS, 6.5 / 22.42, 0.020);
    TEST_ASSERT_EQ_DBL((double)c_pack[BOOSTER_PACK_TYPE_BUFFOON] / STAT_DRAWS, 1.95 / 22.42, 0.015);
    TEST_ASSERT_EQ_DBL((double)c_pack[BOOSTER_PACK_TYPE_SPECTRAL] / STAT_DRAWS, 0.97 / 22.42, 0.012);
}

// ---------------------------------------------------------------------------
// 3. Edition rates (balatro_src/functions/common_events.lua:2051-2076)
//    Base (mod=1): Base 96.0%, Foil 2.0%, Holo 1.4%, Poly 0.3%, Neg 0.3%
//    Hone (mod=2): Base 92.0%, Foil 4.0%, Holo 2.8%, Poly 0.9%, Neg 0.3%
//    Glow Up (mod=4): Base 84.0%, Foil 8.0%, Holo 5.6%, Poly 2.1%, Neg 0.3%
// ---------------------------------------------------------------------------
static void test_rate_editions(void)
{
    struct GameState st;

    // Base edition_rate = 1
    TEST_CASE();
    memset(&st, 0, sizeof(st));
    rng_set_seed("RT18ED1");
    int c1[CARD_EDITION_COUNT] = { 0 };
    for (int i = 0; i < STAT_DRAWS; i++) c1[voucher_poll_joker_edition(&st)]++;
    // Tolerance: +/- 0.015 Base, +/- 0.010 Foil/Holo, +/- 0.004 Poly/Neg (~7 SE at p=0.003)
    TEST_ASSERT_EQ_DBL((double)c1[CARD_EDITION_BASE] / STAT_DRAWS, 0.960, 0.015);
    TEST_ASSERT_EQ_DBL((double)c1[CARD_EDITION_FOIL] / STAT_DRAWS, 0.020, 0.010);
    TEST_ASSERT_EQ_DBL((double)c1[CARD_EDITION_HOLOGRAPHIC] / STAT_DRAWS, 0.014, 0.010);
    TEST_ASSERT_EQ_DBL((double)c1[CARD_EDITION_POLYCHROME] / STAT_DRAWS, 0.003, 0.004);
    TEST_ASSERT_EQ_DBL((double)c1[CARD_EDITION_NEGATIVE] / STAT_DRAWS, 0.003, 0.004);

    // Hone edition_rate = 2 (Negative stays 0.3%)
    TEST_CASE();
    st.vouchers_owned[VOUCHER_HONE] = true;
    rng_set_seed("RT18ED2");
    int c2[CARD_EDITION_COUNT] = { 0 };
    for (int i = 0; i < STAT_DRAWS; i++) c2[voucher_poll_joker_edition(&st)]++;
    TEST_ASSERT_EQ_DBL((double)c2[CARD_EDITION_BASE] / STAT_DRAWS, 0.920, 0.015);
    TEST_ASSERT_EQ_DBL((double)c2[CARD_EDITION_FOIL] / STAT_DRAWS, 0.040, 0.010);
    TEST_ASSERT_EQ_DBL((double)c2[CARD_EDITION_HOLOGRAPHIC] / STAT_DRAWS, 0.028, 0.010);
    TEST_ASSERT_EQ_DBL((double)c2[CARD_EDITION_POLYCHROME] / STAT_DRAWS, 0.009, 0.006);
    TEST_ASSERT_EQ_DBL((double)c2[CARD_EDITION_NEGATIVE] / STAT_DRAWS, 0.003, 0.004);

    // Glow Up edition_rate = 4 (Negative stays 0.3%)
    TEST_CASE();
    st.vouchers_owned[VOUCHER_GLOW_UP] = true;
    rng_set_seed("RT18ED4");
    int c4[CARD_EDITION_COUNT] = { 0 };
    for (int i = 0; i < STAT_DRAWS; i++) c4[voucher_poll_joker_edition(&st)]++;
    TEST_ASSERT_EQ_DBL((double)c4[CARD_EDITION_BASE] / STAT_DRAWS, 0.840, 0.015);
    TEST_ASSERT_EQ_DBL((double)c4[CARD_EDITION_FOIL] / STAT_DRAWS, 0.080, 0.015);
    TEST_ASSERT_EQ_DBL((double)c4[CARD_EDITION_HOLOGRAPHIC] / STAT_DRAWS, 0.056, 0.012);
    TEST_ASSERT_EQ_DBL((double)c4[CARD_EDITION_POLYCHROME] / STAT_DRAWS, 0.021, 0.008);
    TEST_ASSERT_EQ_DBL((double)c4[CARD_EDITION_NEGATIVE] / STAT_DRAWS, 0.003, 0.004);

    // Illusion shop playing cards (UI_definitions.lua:772, 786-794: 40% enhanced, 20% edition split 50/35/15)
    TEST_CASE();
    memset(&st, 0, sizeof(st));
    st.vouchers_owned[VOUCHER_ILLUSION] = true;
    rng_set_seed("RT18ILL");
    int enh = 0, ed_foil = 0, ed_holo = 0, ed_poly = 0, sealed = 0;
    for (int i = 0; i < STAT_DRAWS; i++)
    {
        struct Card card;
        memset(&card, 0, sizeof(card));
        voucher_illusion_roll_card(&st, &card);
        if (card.enhancement != CARD_ENHANCEMENT_NONE) enh++;
        if (card.edition == CARD_EDITION_FOIL) ed_foil++;
        else if (card.edition == CARD_EDITION_HOLOGRAPHIC) ed_holo++;
        else if (card.edition == CARD_EDITION_POLYCHROME) ed_poly++;
        if (card.seal != CARD_SEAL_NONE) sealed++;
    }
    // Tolerance: +/- 0.020 enhanced/sealed, +/- 0.015 foil/holo, +/- 0.010 poly
    TEST_ASSERT_EQ_DBL((double)enh / STAT_DRAWS, 0.40, 0.020);
    TEST_ASSERT_EQ_DBL((double)ed_foil / STAT_DRAWS, 0.10, 0.015);
    TEST_ASSERT_EQ_DBL((double)ed_holo / STAT_DRAWS, 0.07, 0.015);
    TEST_ASSERT_EQ_DBL((double)ed_poly / STAT_DRAWS, 0.03, 0.010);
    TEST_ASSERT_EQ_DBL((double)sealed / STAT_DRAWS, 0.20, 0.020);
}

// ---------------------------------------------------------------------------
// 3b. Standard Pack cards (card.lua:1706-1720, poll_edition common_events.lua:2051)
//    Enhanced 40% (uniform over 8, Stone included), seal 20% (uniform over 4),
//    edition poll mod=2*edition_rate, no Negative: Foil 4%, Holo 2.8%, Poly 1.2%.
// ---------------------------------------------------------------------------
void game_util_roll_standard_pack_card(int *enhancement, int *edition, int *seal);

static void standard_pack_stats(int rate_voucher, const char *seed, double base, double foil, double holo, double poly)
{
    rates_fresh_run(seed);
    if (rate_voucher >= 0) g_game_state.vouchers_owned[rate_voucher] = true;
    int enh[CARD_ENHANCEMENT_COUNT] = { 0 }, ed[CARD_EDITION_COUNT] = { 0 }, seal[5] = { 0 };
    for (int i = 0; i < STAT_DRAWS; i++)
    {
        int e, d, s;
        game_util_roll_standard_pack_card(&e, &d, &s);
        enh[e]++; ed[d]++; seal[s]++;
    }
    // Tolerances (n=10000): enhanced/sealed +/-0.025 (~5 SE), each enhancement/seal kind +/-0.015,
    // editions +/-0.015 base, +/-0.012 foil, +/-0.010 holo, +/-0.008 poly.
    TEST_CASE();
    TEST_ASSERT_EQ_DBL(1.0 - (double)enh[CARD_ENHANCEMENT_NONE] / STAT_DRAWS, 0.40, 0.025);
    for (int k = 1; k < CARD_ENHANCEMENT_COUNT; k++) TEST_ASSERT_EQ_DBL((double)enh[k] / STAT_DRAWS, 0.05, 0.015);
    TEST_ASSERT_EQ_DBL(1.0 - (double)seal[CARD_SEAL_NONE] / STAT_DRAWS, 0.20, 0.025);
    for (int k = 1; k <= 4; k++) TEST_ASSERT_EQ_DBL((double)seal[k] / STAT_DRAWS, 0.05, 0.015);
    TEST_ASSERT_EQ_DBL((double)ed[CARD_EDITION_BASE] / STAT_DRAWS, base, 0.015);
    TEST_ASSERT_EQ_DBL((double)ed[CARD_EDITION_FOIL] / STAT_DRAWS, foil, 0.012);
    TEST_ASSERT_EQ_DBL((double)ed[CARD_EDITION_HOLOGRAPHIC] / STAT_DRAWS, holo, 0.010);
    TEST_ASSERT_EQ_DBL((double)ed[CARD_EDITION_POLYCHROME] / STAT_DRAWS, poly, 0.008);
    TEST_ASSERT_EQ_INT(ed[CARD_EDITION_NEGATIVE], 0);
}

static void test_rate_standard_pack(void)
{
    standard_pack_stats(-1, "RT18STD1", 0.920, 0.040, 0.028, 0.012);
    standard_pack_stats(VOUCHER_HONE, "RT18STD2", 0.840, 0.080, 0.056, 0.024);
}

// ---------------------------------------------------------------------------
// 4. Sticker rates per stake (balatro_src/functions/common_events.lua:2134,
//    balatro_src/game.lua:2001-2007: Black Stake+ rolls 30% Eternal;
//    Perishable and Rental stickers do not exist in 1.0.0n)
// ---------------------------------------------------------------------------
static void test_rate_stickers_per_stake(void)
{
    struct GameState st;
    struct Joker j;

    for (int stake = STAKE_WHITE; stake <= STAKE_GOLD; stake++)
    {
        TEST_CASE();
        memset(&st, 0, sizeof(st));
        st.selected_stake = stake;
        rng_set_seed("RT18STK");

        int n_et = 0, n_per = 0, n_ren = 0;
        for (int i = 0; i < STAT_DRAWS; i++)
        {
            memset(&j, 0, sizeof(j));
            j.type = JOKER_TYPE_JOKER;
            stake_roll_joker_stickers(&st, &j);
            if (j.eternal) n_et++;
            if (j.perishable) n_per++;
            if (j.rental) n_ren++;
        }

        // Tolerance: +/- 0.020 (~4.4 SE at p=0.30)
        // balatro_src/game.lua:2001: enable_eternals_in_shop on Black Stake+
        double exp_et = (stake >= STAKE_BLACK) ? 0.30 : 0.0;
        if (exp_et == 0.0) TEST_ASSERT_EQ_INT(n_et, 0);
        else TEST_ASSERT_EQ_DBL((double)n_et / STAT_DRAWS, exp_et, 0.020);
        // 1.0.1f: Perishable is the (0.4, 0.7] band on Orange+, Rental is a separate 30% on Gold
        double exp_per = (stake >= STAKE_ORANGE) ? 0.30 : 0.0;
        double exp_ren = (stake >= STAKE_GOLD) ? 0.30 : 0.0;
        if (exp_per == 0.0) TEST_ASSERT_EQ_INT(n_per, 0);
        else TEST_ASSERT_EQ_DBL((double)n_per / STAT_DRAWS, exp_per, 0.020);
        if (exp_ren == 0.0) TEST_ASSERT_EQ_INT(n_ren, 0);
        else TEST_ASSERT_EQ_DBL((double)n_ren / STAT_DRAWS, exp_ren, 0.020);
    }

    // Compatibility gates on Gold Stake: Gros Michel (no Eternal), Green Joker (Eternal compat)
    TEST_CASE();
    memset(&st, 0, sizeof(st));
    st.selected_stake = STAKE_GOLD;
    rng_set_seed("RT18STKG");
    int gm_et = 0, gm_per = 0, gm_ren = 0;
    int gj_et = 0, gj_per = 0, gj_ren = 0;
    for (int i = 0; i < STAT_DRAWS; i++)
    {
        memset(&j, 0, sizeof(j));
        j.type = JOKER_TYPE_GROS_MICHEL;
        stake_roll_joker_stickers(&st, &j);
        if (j.eternal) gm_et++;
        if (j.perishable) gm_per++;
        if (j.rental) gm_ren++;

        memset(&j, 0, sizeof(j));
        j.type = JOKER_TYPE_GREEN_JOKER;
        stake_roll_joker_stickers(&st, &j);
        if (j.eternal) gj_et++;
        if (j.perishable) gj_per++;
        if (j.rental) gj_ren++;
    }
    TEST_ASSERT_EQ_INT(gm_et, 0);
    TEST_ASSERT_EQ_DBL((double)gm_per / STAT_DRAWS, 0.30, 0.020);
    TEST_ASSERT_EQ_DBL((double)gm_ren / STAT_DRAWS, 0.30, 0.020);
    TEST_ASSERT_EQ_DBL((double)gj_et / STAT_DRAWS, 0.30, 0.020);
    TEST_ASSERT_EQ_INT(gj_per, 0);
    TEST_ASSERT_EQ_DBL((double)gj_ren / STAT_DRAWS, 0.30, 0.020);
}

// ---------------------------------------------------------------------------
// 5. Lucky Card and Wheel of Fortune with Oops! All 6s
//    Lucky: balatro_src/card.lua:944 (1/5 mult), :1024 (1/15 money)
//    Wheel: balatro_src/card.lua:1418 (1/4), :1432 poll_edition (50/35/15)
//    Oops! All 6s doubles numerator per copy (card.lua:576)
// ---------------------------------------------------------------------------
static void test_rate_lucky_and_wheel_with_oops(void)
{
    // Lucky probabilities (1/5 mult, 1/15 money) with 0, 1, 2 Oops! All 6s
    const double exp_mult[3]  = { 1.0 / 5.0,  2.0 / 5.0,  4.0 / 5.0  };
    const double exp_money[3] = { 1.0 / 15.0, 2.0 / 15.0, 4.0 / 15.0 };

    for (int oops = 0; oops <= 2; oops++)
    {
        TEST_CASE();
        rates_fresh_run("RT18LCK");
        for (int k = 0; k < oops; k++) rates_add_joker(JOKER_TYPE_OOPS_ALL_6S);
        rng_set_seed("RT18LCK");

        int hits_mult = 0, hits_money = 0;
        for (int i = 0; i < STAT_DRAWS; i++)
        {
            if (game_util_chance_occurs(1, 5)) hits_mult++;
            if (game_util_chance_occurs(1, 15)) hits_money++;
        }
        // Tolerance: +/- 0.020 for mult, +/- 0.015 (0/1 oops) or +/- 0.020 (2 oops) for money
        TEST_ASSERT_EQ_DBL((double)hits_mult / STAT_DRAWS, exp_mult[oops], 0.020);
        TEST_ASSERT_EQ_DBL((double)hits_money / STAT_DRAWS, exp_money[oops], oops == 2 ? 0.020 : 0.015);
    }

    // End-to-end Lucky Card scoring through automated_event_score with 1 Oops! All 6s
    // (2000 scripted hands: +20 Mult at 40% +/- 0.04, +$20 at 13.33% +/- 0.03)
    TEST_CASE();
    {
        int mult_hits = 0, money_hits = 0;
        const int E2E_RUNS = 2000;
        rates_fresh_run("RT18LE2E");
        rates_add_joker(JOKER_TYPE_OOPS_ALL_6S);
        rng_set_seed("RT18LE2E");

        for (int i = 0; i < E2E_RUNS; i++)
        {
            automated_event_clear();
            event_init();
            g_game_state.all_cards.card_count = 0;
            g_game_state.full_deck.card_count = 0;
            g_game_state.hand.card_count = 0;
            g_game_state.played_hand.card_count = 0;
            rates_add_hand_card(CARD_RANK_ACE, CARD_SUIT_SPADES, CARD_ENHANCEMENT_LUCKY, true);
            g_game_state.selected_cards_count = 1;
            g_game_state.wealth = 10;
            g_game_state.score = 0;
            g_game_state.current_hands = 3;
            g_game_state.current_discards = 3;
            g_game_state.current_blinds[g_game_state.blind].mult = 1000.0f;

            automated_event_set(RT18_EVENT_SCORE, 0);
            for (int step = 0; step < 5000 && g_game_state.score == 0.0 && g_automated_event_stack_pos >= 0; step++)
            {
                automated_event_run();
            }
            // High Card Ace base: 16 chips x 1 mult = 16; with Lucky +20 mult -> 16 x 21 = 336
            if (g_game_state.score > 100.0) mult_hits++;
            if (g_game_state.wealth >= 30) money_hits++;
        }
        // Tolerance for N=2000: +/- 0.040 mult (~3.6 SE), +/- 0.030 money (~3.9 SE)
        TEST_ASSERT_EQ_DBL((double)mult_hits / E2E_RUNS, 0.40, 0.040);
        TEST_ASSERT_EQ_DBL((double)money_hits / E2E_RUNS, 2.0 / 15.0, 0.030);
    }

    // Wheel of Fortune through real automated_event_use_tarot (10,000 trials per Oops count)
    // 0 Oops -> 25% hit, 75% Nope!; 1 Oops -> 50% hit; 2 Oops -> 100% hit + 50/35/15 editions
    const double exp_wheel[3] = { 0.25, 0.50, 1.00 };
    for (int oops = 0; oops <= 2; oops++)
    {
        TEST_CASE();
        rates_fresh_run("RT18WHL");
        rates_add_joker(JOKER_TYPE_JOKER); // slot 0: editionless target
        for (int k = 0; k < oops; k++) rates_add_joker(JOKER_TYPE_OOPS_ALL_6S);
        // Mark Oops! All 6s as non-base so Wheel always targets slot 0
        for (int k = 1; k < g_game_state.jokers.joker_count; k++)
        {
            g_game_state.jokers.jokers[k].edition = CARD_EDITION_NEGATIVE;
        }
        rng_set_seed("RT18WHL");

        int hits = 0, nopes = 0, foil = 0, holo = 0, poly = 0;
        for (int i = 0; i < STAT_DRAWS; i++)
        {
            automated_event_clear();
            event_init();
            g_game_state.jokers.jokers[0].edition = CARD_EDITION_BASE;
            g_game_state.consumables.item_count = 1;
            g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
            g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_WHEEL_FORTUNE;
            g_game_state.consumables.items[0].tarot.edition = CARD_EDITION_BASE;
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
            g_game_state.highlighted_item = 0;
            memset(&g_game_state.score_number, 0, sizeof(g_game_state.score_number));

            bool saw_nope = false;
            automated_event_set(RT18_EVENT_USE_TAROT, 0);
            for (int step = 0; step < 200 && g_automated_event_stack_pos >= 0; step++)
            {
                automated_event_run();
                event_run();
                if (rates_popup_shown("Nope!", -1))
                {
                    saw_nope = true;
                }
            }

            int ed = g_game_state.jokers.jokers[0].edition;
            if (ed != CARD_EDITION_BASE)
            {
                hits++;
                if (ed == CARD_EDITION_FOIL) foil++;
                else if (ed == CARD_EDITION_HOLOGRAPHIC) holo++;
                else if (ed == CARD_EDITION_POLYCHROME) poly++;
            }
            if (saw_nope) nopes++;
        }

        if (oops == 2)
        {
            TEST_ASSERT_EQ_INT(hits, STAT_DRAWS);
            TEST_ASSERT_EQ_INT(nopes, 0);
            // Guaranteed edition split (common_events.lua:2054-2063): 50% Foil, 35% Holo, 15% Poly
            // Tolerance: +/- 0.020 Foil/Holo, +/- 0.015 Poly
            TEST_ASSERT_EQ_DBL((double)foil / STAT_DRAWS, 0.50, 0.020);
            TEST_ASSERT_EQ_DBL((double)holo / STAT_DRAWS, 0.35, 0.020);
            TEST_ASSERT_EQ_DBL((double)poly / STAT_DRAWS, 0.15, 0.015);
        }
        else
        {
            // Tolerance: +/- 0.020 (~4.0 SE at p=0.50)
            TEST_ASSERT_EQ_DBL((double)hits / STAT_DRAWS, exp_wheel[oops], 0.020);
            TEST_ASSERT_EQ_INT(hits + nopes, STAT_DRAWS);
        }
    }
}

// ---------------------------------------------------------------------------
// 6. 8 Ball "+1 Tarot" popup + safe missing popup regression tests
// ---------------------------------------------------------------------------
static bool run_score_capture_popup(const char *expected_text, int expected_type)
{
    bool found = false;
    automated_event_set(RT18_EVENT_SCORE, 0);
    for (int step = 0; step < 5000 && g_game_state.score == 0.0 && g_automated_event_stack_pos >= 0; step++)
    {
        automated_event_run();
        event_run();
        if (rates_popup_shown(expected_text, expected_type))
        {
            found = true;
        }
    }
    return found;
}

static void test_rates_popups(void)
{
    // 8 Ball creates Tarot and raises "+1 Tarot" popup (with 2 Oops! All 6s -> 100% trigger)
    TEST_CASE();
    rates_fresh_run("RT188B1");
    rates_add_joker(JOKER_TYPE_8_BALL);
    rates_add_joker(JOKER_TYPE_OOPS_ALL_6S);
    rates_add_joker(JOKER_TYPE_OOPS_ALL_6S);
    rates_add_hand_card(CARD_RANK_8, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    g_game_state.selected_cards_count = 1;
    g_game_state.consumables.item_count = 0;
    bool saw_tarot = run_score_capture_popup("+1 Tarot", RT18_POPUP_TAROT);
    TEST_ASSERT(saw_tarot);
    TEST_ASSERT_EQ_INT(g_game_state.consumables.item_count, 1);
    TEST_ASSERT_EQ_INT(g_game_state.consumables.items[0].type, ITEM_TYPE_TAROT);

    // 8 Ball with full consumables creates no Tarot and raises no "+1 Tarot" popup
    TEST_CASE();
    rates_fresh_run("RT188B2");
    rates_add_joker(JOKER_TYPE_8_BALL);
    rates_add_joker(JOKER_TYPE_OOPS_ALL_6S);
    rates_add_joker(JOKER_TYPE_OOPS_ALL_6S);
    rates_add_hand_card(CARD_RANK_8, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, true);
    g_game_state.selected_cards_count = 1;
    g_game_state.consumable_slots = 1;
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.edition = CARD_EDITION_BASE;
    bool saw_tarot_full = run_score_capture_popup("+1 Tarot", RT18_POPUP_TAROT);
    TEST_ASSERT(!saw_tarot_full);
    TEST_ASSERT_EQ_INT(g_game_state.consumables.item_count, 1);

    // Space Joker raises "Level Up!" (with 2 Oops! All 6s -> 100%)
    TEST_CASE();
    rates_fresh_run("RT18SPC");
    rates_add_joker(JOKER_TYPE_SPACE_JOKER);
    rates_add_joker(JOKER_TYPE_OOPS_ALL_6S);
    rates_add_joker(JOKER_TYPE_OOPS_ALL_6S);
    rates_add_hand_card(CARD_RANK_ACE, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    g_game_state.selected_cards_count = 1;
    TEST_ASSERT(run_score_capture_popup("Level Up!", RT18_POPUP_FILTER));

    // DNA raises "Copied!" on first single-card hand
    TEST_CASE();
    rates_fresh_run("RT18DNA");
    rates_add_joker(JOKER_TYPE_DNA);
    rates_add_hand_card(CARD_RANK_KING, CARD_SUIT_DIAMONDS, CARD_ENHANCEMENT_NONE, true);
    g_game_state.selected_cards_count = 1;
    g_game_state.hands_played_in_round = 0;
    TEST_ASSERT(run_score_capture_popup("Copied!", RT18_POPUP_BLUE));

    // Spare Trousers raises "Upgrade!" on Two Pair
    TEST_CASE();
    rates_fresh_run("RT18TRS");
    rates_add_joker(JOKER_TYPE_SPARE_TROUSERS);
    rates_add_hand_card(CARD_RANK_7, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    rates_add_hand_card(CARD_RANK_7, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, true);
    rates_add_hand_card(CARD_RANK_4, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, true);
    rates_add_hand_card(CARD_RANK_4, CARD_SUIT_DIAMONDS, CARD_ENHANCEMENT_NONE, true);
    g_game_state.selected_cards_count = 4;
    TEST_ASSERT(run_score_capture_popup("Upgrade!", RT18_POPUP_RED));

    // Hiker raises "Upgrade!" (blue) on scored card
    TEST_CASE();
    rates_fresh_run("RT18HIK");
    rates_add_joker(JOKER_TYPE_HIKER);
    rates_add_hand_card(CARD_RANK_9, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, true);
    g_game_state.selected_cards_count = 1;
    TEST_ASSERT(run_score_capture_popup("Upgrade!", RT18_POPUP_BLUE));

    // Ride the Bus raises "Reset" on face card when streak > 0
    TEST_CASE();
    rates_fresh_run("RT18BUS");
    rates_add_joker(JOKER_TYPE_RIDE_THE_BUS);
    g_game_state.jokers.jokers[0].param1 = 4;
    rates_add_hand_card(CARD_RANK_JACK, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    g_game_state.selected_cards_count = 1;
    TEST_ASSERT(run_score_capture_popup("Reset", RT18_POPUP_FILTER));

    // Debuffed card raises "Debuffed"
    TEST_CASE();
    rates_fresh_run("RT18DEB");
    struct Card *dc = rates_add_hand_card(CARD_RANK_ACE, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    dc->debuffed = true;
    g_game_state.selected_cards_count = 1;
    TEST_ASSERT(run_score_capture_popup("Debuffed", RT18_POPUP_RED));
}

// ---------------------------------------------------------------------------
// 7. Double Tag draw-state invariants (src/core/tags.c + draw.c contract)
// ---------------------------------------------------------------------------
static void test_rates_double_tag_state(void)
{
    TEST_CASE();
    struct GameState st;
    memset(&st, 0, sizeof(st));
    st.ante = 1;
    rng_set_seed("RT18DTAG");
    tag_init_run(&st);
    TEST_ASSERT_EQ_INT(st.double_tags, 0);
    TEST_ASSERT_EQ_INT(st.active_tag_count, 0);

    tag_add(&st, TAG_DOUBLE, GAME_POKER_HAND_NONE);
    TEST_ASSERT_EQ_INT(st.double_tags, 1);
    TEST_ASSERT_EQ_INT(st.active_tag_count, 1);

    tag_add(&st, TAG_DOUBLE, GAME_POKER_HAND_NONE);
    tag_add(&st, TAG_DOUBLE, GAME_POKER_HAND_NONE);
    TEST_ASSERT_EQ_INT(st.double_tags, 3);
    TEST_ASSERT_EQ_INT(st.active_tag_count, 3);

    // Non-double tag consumes all 3 Double Tags and creates 1 + 3 = 4 copies
    tag_add(&st, TAG_INVESTMENT, GAME_POKER_HAND_NONE);
    TEST_ASSERT_EQ_INT(st.double_tags, 0);
    TEST_ASSERT_EQ_INT(st.active_tag_count, 4);
    for (int i = 0; i < 4; i++)
    {
        TEST_ASSERT_EQ_INT(st.active_tags[i].type, TAG_INVESTMENT);
    }
}

// Popups are pointer-free for jokers (BUG-1) and several can show at once (RISK-2)
static void test_rates_popup_ring(void)
{
    TEST_CASE();
    rates_fresh_run("RT18RNG");
    rates_add_joker(JOKER_TYPE_JOKER);
    rates_add_joker(JOKER_TYPE_JOKER);
    g_game_state.jokers.jokers[0].draw.x = 100.0f;
    g_game_state.jokers.jokers[0].draw.y = 150.0f;
    g_game_state.jokers.jokers[1].draw.x = 200.0f;
    g_game_state.jokers.jokers[1].draw.y = 150.0f;

    event_add_show_text_joker(0, SCORE_NUMBER_TEXT_RED, "First", 30);
    event_add_show_text_joker(1, SCORE_NUMBER_TEXT_BLUE, "Second", 30);
    // joker 0 is removed right after queueing, as Gros Michel/Ramen/Mr Bones do
    game_remove_joker(0);
    event_run();
    TEST_ASSERT(rates_popup_shown("First", SCORE_NUMBER_TEXT_RED));
    TEST_ASSERT(rates_popup_shown("Second", SCORE_NUMBER_TEXT_BLUE));
    for (int i = 0; i < SCORE_POPUP_COUNT; i++)
    {
        if (strcmp(g_game_state.score_number[i].text, "First") == 0)
        {
            TEST_ASSERT(g_game_state.score_number[i].fixed);
            TEST_ASSERT_EQ_DBL(g_game_state.score_number[i].x, 100.0 + CARD_WIDTH / 2.0, 0.01);
        }
    }

    // a burst of 20 events no longer overflows the pool
    event_init();
    int queued = 0;
    for (int i = 0; i < 20; i++)
    {
        if (event_add_show_text(0, EVENT_CARD_LOCATION_CONSUMABLES, SCORE_NUMBER_TEXT_RED, "x", 30) >= 0) queued++;
    }
    TEST_ASSERT_EQ_INT(queued, 20);
    event_init();
}

int test_rates(void)
{
    g_test_failures = 0;

    test_rate_joker_rarity();
    test_rate_shop_card_types();
    test_rate_editions();
    test_rate_standard_pack();
    test_rate_stickers_per_stake();
    test_rate_lucky_and_wheel_with_oops();
    test_rates_popups();
    test_rates_popup_ring();
    test_rates_double_tag_state();

    automated_event_clear();
    event_init();
    if (g_test_failures == 0) printf("test_rates: OK\n");
    return g_test_failures;
}

#ifdef TEST_RATES_STANDALONE
int g_test_failures = 0;
int g_test_assertions = 0;
int g_test_cases = 0;

int main(void)
{
    int f = test_rates();
    printf("SUITE %-12s %s  cases=%d assertions=%d\n", "rates", f ? "FAIL" : "PASS",
           g_test_cases, g_test_assertions);
    if (f == 0) printf("ALL TESTS PASSED\n");
    return f ? 1 : 0;
}
#elif defined(__GNUC__)
// tests/test_main.c is outside RT18's editable file list, so run test_rates
// automatically when tests_run.exe executes (can be moved into SUITES[] on merge).
static void __attribute__((constructor)) rates_auto_register(void)
{
    int before_a = g_test_assertions, before_c = g_test_cases;
    int f = test_rates();
    printf("SUITE %-12s %s  cases=%d assertions=%d\n", "rates", f ? "FAIL" : "PASS",
           g_test_cases - before_c, g_test_assertions - before_a);
    fflush(stdout);
    if (f) exit(1);
}
#endif
