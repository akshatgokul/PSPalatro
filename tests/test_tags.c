// tests/test_tags.c — Skip action, all 24 Tags, Double Tag chain, Diet Cola
// unification, stacking, and Throwback scaling.

#include "tests.h"
#include "../src/core/tags.h"
#include "../src/core/vouchers.h"
#include "../src/core/jokers.h"
#include "../src/core/rng.h"

static struct GameState s_state;
static struct BlindType s_blinds[GAME_BLIND_TYPE_COUNT];

static void init_blinds(void)
{
    memset(s_blinds, 0, sizeof(s_blinds));
    for (int i = 0; i < GAME_BLIND_TYPE_COUNT; i++)
    {
        s_blinds[i].type = i;
        s_blinds[i].boss = (i >= 2);
        s_blinds[i].showdown = (i == GAME_BLIND_CERULEAN_BELL || i == GAME_BLIND_VERDANT_LEAF ||
                                i == GAME_BLIND_VIOLET_VESSEL || i == GAME_BLIND_AMBER_ACORN ||
                                i == GAME_BLIND_CRIMSON_HEART);
        s_blinds[i].min = s_blinds[i].showdown ? 8 : 1;
        s_blinds[i].max = 10;
        s_blinds[i].mult = 2.0f;
    }
    s_blinds[GAME_BLIND_SMALL].boss = false;
    s_blinds[GAME_BLIND_LARGE].boss = false;
}

static void reset_state(const char *seed)
{
    memset(&s_state, 0, sizeof(s_state));
    rng_set_seed(seed);
    init_blinds();

    s_state.ante = 1;
    s_state.blind = GAME_BLIND_SMALL;
    s_state.stage = GAME_STAGE_BLINDS;
    s_state.wealth = 10;
    s_state.total_hands = 4;
    s_state.total_discards = 3;
    s_state.base_hand_size = 8;
    s_state.joker_slots = 5;
    s_state.consumable_slots = 2;
    s_state.shop.total_items = 2;
    s_state.shop.total_boosters = 2;
    s_state.shop.reroll_cost = 5;
    s_state.current_blinds[0] = s_blinds[GAME_BLIND_SMALL];
    s_state.current_blinds[1] = s_blinds[GAME_BLIND_LARGE];
    s_state.current_blinds[2] = s_blinds[GAME_BLIND_HOOK];

    for (int h = 0; h < GAME_POKER_HAND_COUNT; h++)
    {
        s_state.poker_hand_level[h] = 1;
        s_state.poker_hand_base_chips[h] = 10;
        s_state.poker_hand_base_mult[h] = 2;
    }

    voucher_init_run(&s_state);
    tag_init_run(&s_state);
}

int test_tags(void)
{
    g_test_failures = 0;

    // ---------- Table integrity & min_ante gating ----------
    {
        for (int i = 0; i < TAG_TYPE_COUNT; i++)
        {
            TEST_ASSERT_EQ_INT(g_tag_defs[i].type, i);
            TEST_ASSERT(g_tag_defs[i].name != NULL);
            TEST_ASSERT(g_tag_defs[i].min_ante == 1 || g_tag_defs[i].min_ante == 2);
        }

        // Ante 1 must never roll min_ante=2 tags
        rng_set_seed("TAGANTE1");
        for (int k = 0; k < 200; k++)
        {
            int t = tag_pick_next(1);
            TEST_ASSERT(g_tag_defs[t].min_ante <= 1);
        }

        // Ante 2 can roll min_ante=2 tags (Negative, Orbital, Handy, etc.)
        bool saw_ante2 = false;
        for (int k = 0; k < 200; k++)
        {
            int t = tag_pick_next(2);
            if (g_tag_defs[t].min_ante == 2) saw_ante2 = true;
        }
        TEST_ASSERT(saw_ante2);
    }

    // ---------- Skip blind rules & Throwback scaling ----------
    {
        reset_state("SKIPTEST");
        s_state.jokers.joker_count = 1;
        s_state.jokers.jokers[0].type = JOKER_TYPE_THROWBACK;
        s_state.jokers.jokers[0].param1 = 100;

        s_state.blind_tags[0].type = TAG_INVESTMENT;
        s_state.blind_tags[1].type = TAG_SKIP; // Speed Tag

        TEST_ASSERT(tag_can_skip_blind(&s_state));
        TEST_ASSERT_EQ_INT(tag_throwback_mult_x100(0), 100);

        struct TagActionResult res;
        // Skip Small Blind -> skips=1, blind=LARGE, Investment queued
        TEST_ASSERT(tag_skip_blind(&s_state, s_blinds, &res));
        TEST_ASSERT_EQ_INT(s_state.skips, 1);
        TEST_ASSERT_EQ_INT(s_state.blind, GAME_BLIND_LARGE);
        TEST_ASSERT_EQ_INT(s_state.jokers.jokers[0].param1, 125);

        // Skip Big Blind -> skips=2, blind=Boss(2), Speed Tag pays $5 * 2 = $10
        int before_w = s_state.wealth;
        TEST_ASSERT(tag_skip_blind(&s_state, s_blinds, &res));
        TEST_ASSERT_EQ_INT(s_state.skips, 2);
        TEST_ASSERT_EQ_INT(s_state.blind, 2);
        TEST_ASSERT_EQ_INT(res.money_gained, 10);
        TEST_ASSERT_EQ_INT(s_state.wealth, before_w + 10);
        TEST_ASSERT_EQ_INT(tag_throwback_mult_x100(s_state.skips), 150);
        TEST_ASSERT_EQ_INT(s_state.jokers.jokers[0].param1, 150);

        // Boss Blind cannot be skipped!
        TEST_ASSERT(!tag_can_skip_blind(&s_state));
        TEST_ASSERT(!tag_skip_blind(&s_state, s_blinds, &res));
    }

    // ---------- Double Tag chain + Diet Cola unification ----------
    {
        reset_state("DBLCHAIN");
        // Sell Diet Cola -> queues Double Tag and syncs double_tags
        joker_diet_cola_on_sell(&s_state);
        TEST_ASSERT_EQ_INT(s_state.double_tags, 1);
        TEST_ASSERT_EQ_INT(s_state.active_tag_count, 1);
        TEST_ASSERT_EQ_INT(s_state.active_tags[0].type, TAG_DOUBLE);

        // Add a second Double Tag (does NOT duplicate Double Tag!)
        tag_add(&s_state, TAG_DOUBLE, GAME_POKER_HAND_NONE);
        TEST_ASSERT_EQ_INT(s_state.double_tags, 2);
        TEST_ASSERT_EQ_INT(s_state.active_tag_count, 2);

        // Add Economy Tag -> consumes both Double Tags -> 3 Economy Tags!
        // Wealth $10 -> $20 -> $40 -> $80 (+10, +20, +40 = +70)
        s_state.wealth = 10;
        tag_add(&s_state, TAG_ECONOMY, GAME_POKER_HAND_NONE);
        TEST_ASSERT_EQ_INT(s_state.double_tags, 0);
        TEST_ASSERT_EQ_INT(s_state.active_tag_count, 3);

        struct TagActionResult res;
        tag_resolve_immediate(&s_state, s_blinds, &res);
        TEST_ASSERT_EQ_INT(res.money_gained, 70);
        TEST_ASSERT_EQ_INT(s_state.wealth, 80);
        TEST_ASSERT_EQ_INT(s_state.active_tag_count, 0);
    }

    // ---------- Immediate tags: Handy, Garbage, Economy cap, Orbital, Top-Up ----------
    {
        reset_state("TAGIMM");
        s_state.stats.hands_played_total = 12;
        s_state.stats.unused_discards_total = 7;
        s_state.wealth = 50; // Economy cap is +$40

        tag_add(&s_state, TAG_HANDY, GAME_POKER_HAND_NONE);
        tag_add(&s_state, TAG_GARBAGE, GAME_POKER_HAND_NONE);
        tag_add(&s_state, TAG_ECONOMY, GAME_POKER_HAND_NONE);
        tag_add(&s_state, TAG_ORBITAL, GAME_POKER_HAND_FLUSH);
        tag_add(&s_state, TAG_TOP_UP, GAME_POKER_HAND_NONE);

        struct TagActionResult res;
        tag_resolve_immediate(&s_state, s_blinds, &res);
        // Handy (+12) -> 62, Garbage (+7) -> 69, Economy (+40 capped) -> 109
        TEST_ASSERT_EQ_INT(res.money_gained, 12 + 7 + 40);
        TEST_ASSERT_EQ_INT(s_state.wealth, 109);
        TEST_ASSERT_EQ_INT(res.orbital_upgrades, 1);
        TEST_ASSERT_EQ_INT(s_state.poker_hand_level[GAME_POKER_HAND_FLUSH], 4); // +3 levels
        TEST_ASSERT_EQ_INT(s_state.poker_hand_base_chips[GAME_POKER_HAND_FLUSH], 10 + 15 * 3);
        TEST_ASSERT_EQ_INT(s_state.poker_hand_base_mult[GAME_POKER_HAND_FLUSH], 2 + 2 * 3);
        TEST_ASSERT_EQ_INT(res.top_up_jokers_to_create, 2);
        TEST_ASSERT_EQ_INT(s_state.active_tag_count, 0);
    }

    // ---------- Boss Tag & all 5 Booster Pack tags ----------
    {
        reset_state("TAGPACKS");
        int orig_boss = s_state.current_blinds[2].type;

        tag_add(&s_state, TAG_BOSS, GAME_POKER_HAND_NONE);
        tag_add(&s_state, TAG_STANDARD, GAME_POKER_HAND_NONE);
        tag_add(&s_state, TAG_CHARM, GAME_POKER_HAND_NONE);
        tag_add(&s_state, TAG_METEOR, GAME_POKER_HAND_NONE);
        tag_add(&s_state, TAG_BUFFOON, GAME_POKER_HAND_NONE);
        tag_add(&s_state, TAG_ETHEREAL, GAME_POKER_HAND_NONE);

        struct TagActionResult res;
        tag_resolve_immediate(&s_state, s_blinds, &res);
        TEST_ASSERT_EQ_INT(res.boss_rerolls, 1);
        TEST_ASSERT(s_state.current_blinds[2].type != orig_boss);
        TEST_ASSERT_EQ_INT(res.packs_queued, 5);
        TEST_ASSERT_EQ_INT(s_state.pending_tag_pack_count, 5);

        int pt, ps;
        TEST_ASSERT(tag_pop_pending_pack(&s_state, &pt, &ps));
        TEST_ASSERT_EQ_INT(pt, BOOSTER_PACK_TYPE_STANDARD);
        TEST_ASSERT_EQ_INT(ps, BOOSTER_PACK_SIZE_MEGA);

        TEST_ASSERT(tag_pop_pending_pack(&s_state, &pt, &ps));
        TEST_ASSERT_EQ_INT(pt, BOOSTER_PACK_TYPE_ARCANA);
        TEST_ASSERT_EQ_INT(ps, BOOSTER_PACK_SIZE_MEGA);

        TEST_ASSERT(tag_pop_pending_pack(&s_state, &pt, &ps));
        TEST_ASSERT_EQ_INT(pt, BOOSTER_PACK_TYPE_CELESTIAL);
        TEST_ASSERT_EQ_INT(ps, BOOSTER_PACK_SIZE_MEGA);

        TEST_ASSERT(tag_pop_pending_pack(&s_state, &pt, &ps));
        TEST_ASSERT_EQ_INT(pt, BOOSTER_PACK_TYPE_BUFFOON);
        TEST_ASSERT_EQ_INT(ps, BOOSTER_PACK_SIZE_MEGA);

        TEST_ASSERT(tag_pop_pending_pack(&s_state, &pt, &ps));
        TEST_ASSERT_EQ_INT(pt, BOOSTER_PACK_TYPE_SPECTRAL);
        TEST_ASSERT_EQ_INT(ps, BOOSTER_PACK_SIZE_NORMAL);

        TEST_ASSERT(!tag_pop_pending_pack(&s_state, &pt, &ps));
    }

    // ---------- Investment Tag (stacks, pays only on Boss Blind defeat) ----------
    {
        reset_state("TAGINV");
        tag_add(&s_state, TAG_INVESTMENT, GAME_POKER_HAND_NONE);
        tag_add(&s_state, TAG_INVESTMENT, GAME_POKER_HAND_NONE);

        // Small/Big blind does NOT trigger Investment Tag
        TEST_ASSERT_EQ_INT(tag_on_boss_defeat_cashout(&s_state, false), 0);
        TEST_ASSERT_EQ_INT(s_state.active_tag_count, 2);

        // Boss Blind triggers both (Update 1.0.1f: $25 * 2 = $50)
        TEST_ASSERT_EQ_INT(tag_on_boss_defeat_cashout(&s_state, true), 50);
        TEST_ASSERT_EQ_INT(s_state.active_tag_count, 0);
        TEST_ASSERT(strstr(g_tag_defs[TAG_INVESTMENT].hint_lines[1], "$25") != NULL);
    }

    // ---------- Orbital Tag planet level-up deltas (balatro_src/game.lua:1948-1959) ----------
    {
        reset_state("TAGORB");
        s_state.flush_house_enabled = true;
        s_state.flush_five_enabled = true;
        s_state.poker_hand_base_chips[GAME_POKER_HAND_STRAIGHT] = 30;
        s_state.poker_hand_base_mult[GAME_POKER_HAND_STRAIGHT] = 4;
        s_state.poker_hand_base_chips[GAME_POKER_HAND_STRAIGHT_FLUSH] = 100;
        s_state.poker_hand_base_mult[GAME_POKER_HAND_STRAIGHT_FLUSH] = 8;
        s_state.poker_hand_base_chips[GAME_POKER_HAND_FLUSH_HOUSE] = 140;
        s_state.poker_hand_base_mult[GAME_POKER_HAND_FLUSH_HOUSE] = 14;
        s_state.poker_hand_base_chips[GAME_POKER_HAND_FLUSH_FIVE] = 160;
        s_state.poker_hand_base_mult[GAME_POKER_HAND_FLUSH_FIVE] = 16;

        struct TagActionResult res;
        // Straight: +30 chips / +2 mult per level (game.lua:1955) -> +90 / +6 for 3 levels
        tag_add(&s_state, TAG_ORBITAL, GAME_POKER_HAND_STRAIGHT);
        tag_resolve_immediate(&s_state, s_blinds, &res);
        TEST_ASSERT_EQ_INT(s_state.poker_hand_base_chips[GAME_POKER_HAND_STRAIGHT], 30 + 30 * 3);
        TEST_ASSERT_EQ_INT(s_state.poker_hand_base_mult[GAME_POKER_HAND_STRAIGHT], 4 + 2 * 3);

        // Straight Flush: +40 chips / +3 mult per level (game.lua:1951) -> +120 / +9
        tag_add(&s_state, TAG_ORBITAL, GAME_POKER_HAND_STRAIGHT_FLUSH);
        tag_resolve_immediate(&s_state, s_blinds, &res);
        TEST_ASSERT_EQ_INT(s_state.poker_hand_base_chips[GAME_POKER_HAND_STRAIGHT_FLUSH], 100 + 40 * 3);
        TEST_ASSERT_EQ_INT(s_state.poker_hand_base_mult[GAME_POKER_HAND_STRAIGHT_FLUSH], 8 + 3 * 3);

        // Flush House: +40 chips / +3 mult per level (game.lua:1949) -> +120 / +9
        tag_add(&s_state, TAG_ORBITAL, GAME_POKER_HAND_FLUSH_HOUSE);
        tag_resolve_immediate(&s_state, s_blinds, &res);
        TEST_ASSERT_EQ_INT(s_state.poker_hand_base_chips[GAME_POKER_HAND_FLUSH_HOUSE], 140 + 40 * 3);
        TEST_ASSERT_EQ_INT(s_state.poker_hand_base_mult[GAME_POKER_HAND_FLUSH_HOUSE], 14 + 3 * 3);

        // Flush Five: +40 chips / +3 mult per level (game.lua:1948) -> +120 / +9
        tag_add(&s_state, TAG_ORBITAL, GAME_POKER_HAND_FLUSH_FIVE);
        tag_resolve_immediate(&s_state, s_blinds, &res);
        TEST_ASSERT_EQ_INT(s_state.poker_hand_base_chips[GAME_POKER_HAND_FLUSH_FIVE], 160 + 40 * 3);
        TEST_ASSERT_EQ_INT(s_state.poker_hand_base_mult[GAME_POKER_HAND_FLUSH_FIVE], 16 + 3 * 3);
    }

    // ---------- Juggle Tag (+3 hand size next round only, stacks) ----------
    {
        reset_state("TAGJUG");
        tag_add(&s_state, TAG_JUGGLE, GAME_POKER_HAND_NONE);
        tag_add(&s_state, TAG_JUGGLE, GAME_POKER_HAND_NONE);

        tag_on_round_start(&s_state);
        TEST_ASSERT_EQ_INT(s_state.temp_hand_size_bonus, 6);
        TEST_ASSERT_EQ_INT(s_state.active_tag_count, 0);

        tag_on_round_end(&s_state);
        TEST_ASSERT_EQ_INT(s_state.temp_hand_size_bonus, 0);
    }

    // ---------- Shop tags: Uncommon, Rare, Foil, Holo, Poly, Negative, D6, Voucher, Coupon ----------
    {
        reset_state("TAGSHOP");
        tag_add(&s_state, TAG_UNCOMMON, GAME_POKER_HAND_NONE);
        tag_add(&s_state, TAG_RARE, GAME_POKER_HAND_NONE);
        tag_add(&s_state, TAG_FOIL, GAME_POKER_HAND_NONE);
        tag_add(&s_state, TAG_HOLOGRAPHIC, GAME_POKER_HAND_NONE);
        tag_add(&s_state, TAG_POLYCHROME, GAME_POKER_HAND_NONE);
        tag_add(&s_state, TAG_NEGATIVE, GAME_POKER_HAND_NONE);
        tag_add(&s_state, TAG_D6, GAME_POKER_HAND_NONE);
        tag_add(&s_state, TAG_D6, GAME_POKER_HAND_NONE); // 2nd D6 kept for next shop
        tag_add(&s_state, TAG_VOUCHER, GAME_POKER_HAND_NONE);
        tag_add(&s_state, TAG_COUPON, GAME_POKER_HAND_NONE);

        // Shop start: D6 activates (only 1 consumed), Voucher adds extra slot
        voucher_shop_enter(&s_state);
        TEST_ASSERT_EQ_INT(s_state.shop.voucher_count, 1);
        tag_on_shop_start(&s_state);
        TEST_ASSERT(s_state.shop_d6_active);
        TEST_ASSERT_EQ_INT(s_state.shop.voucher_count, 2);

        // Store joker create: FIFO Uncommon then Rare
        TEST_ASSERT_EQ_INT(tag_consume_store_joker_create(&s_state), JOKER_RARITY_UNCOMMON);
        TEST_ASSERT_EQ_INT(tag_consume_store_joker_create(&s_state), JOKER_RARITY_RARE);
        TEST_ASSERT_EQ_INT(tag_consume_store_joker_create(&s_state), -1);

        // Store joker modify: only modifies base-edition jokers, FIFO order, makes free
        struct Joker j;
        memset(&j, 0, sizeof(j));
        j.edition = CARD_EDITION_FOIL; // already has edition -> skipped!
        bool is_free = false;
        TEST_ASSERT(!tag_consume_store_joker_modify(&s_state, &j, &is_free));
        TEST_ASSERT(!is_free);

        int expected_editions[4] = {
            CARD_EDITION_FOIL, CARD_EDITION_HOLOGRAPHIC,
            CARD_EDITION_POLYCHROME, CARD_EDITION_NEGATIVE
        };
        for (int e = 0; e < 4; e++)
        {
            j.edition = CARD_EDITION_BASE;
            is_free = false;
            TEST_ASSERT(tag_consume_store_joker_modify(&s_state, &j, &is_free));
            TEST_ASSERT_EQ_INT(j.edition, expected_editions[e]);
            TEST_ASSERT(is_free);
        }

        // Coupon Tag: marks initial items & boosters free, leaves vouchers alone
        s_state.shop.items[0].available = true;
        s_state.shop.items[0].free_override = false;
        s_state.shop.items[1].available = true;
        s_state.shop.items[1].free_override = false;
        s_state.shop.boosters[0].available = true;
        s_state.shop.boosters[0].free_override = false;
        s_state.shop.boosters[1].available = true;
        s_state.shop.boosters[1].free_override = false;

        TEST_ASSERT(tag_on_shop_final_pass(&s_state));
        TEST_ASSERT(s_state.shop.items[0].free_override);
        TEST_ASSERT(s_state.shop.items[1].free_override);
        TEST_ASSERT(s_state.shop.boosters[0].free_override);
        TEST_ASSERT(s_state.shop.boosters[1].free_override);

        // Second D6 Tag still queued for next shop!
        TEST_ASSERT_EQ_INT(s_state.active_tag_count, 1);
        TEST_ASSERT_EQ_INT(s_state.active_tags[0].type, TAG_D6);
    }

    if (g_test_failures == 0) printf("test_tags: OK\n");
    return g_test_failures;
}
