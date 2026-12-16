// tests/test_save.c — versioned serialization round-trip, checksum, versioning.

#include "tests.h"
#include <string.h>
#include "../src/core/save.h"
#include "../src/core/profile.h"
#include "../src/core/save_pack.h"
#include "../src/core/jokers.h"

static struct GameState g_save_state_a;
static struct GameState g_save_state_b;
static struct GameState g_save_state_c;

// serialize `s`, load into `out`, and require the reload to serialize byte for byte the same
static bool save_reload(const struct GameState *s, struct GameState *out)
{
    size_t n = save_serialized_size(s);
    uint8_t *a = malloc(n), *b = malloc(n);
    bool ok = a != NULL && b != NULL && save_serialize(s, a, n) && save_deserialize(out, a, n);
    if (ok) ok = save_serialized_size(out) == n && save_serialize(out, b, n) && memcmp(a, b, n) == 0;
    free(a);
    free(b);
    return ok;
}

// a field value the reader must refuse (checksum-valid file): set, check, restore, check the original still loads
#define EXPECT_REFUSED(field, bad) do { int old_ = (int)(field); (field) = (bad); \
    TEST_ASSERT(!save_reload(&g_save_state_a, &g_save_state_c)); \
    TEST_ASSERT_EQ_INT(save_last_result(), SAVE_RESULT_CORRUPT); \
    (field) = old_; TEST_ASSERT(save_reload(&g_save_state_a, &g_save_state_c)); } while (0)

// the v6 core block indexes name/hint tables with these on load, so out-of-range values are refused
static void test_core_field_bounds(void)
{
    struct GameState *a = &g_save_state_a;
    TEST_CASE();
    TEST_ASSERT(save_reload(a, &g_save_state_c));
    EXPECT_REFUSED(a->jokers.jokers[0].type, JOKER_TYPE_COUNT);
    EXPECT_REFUSED(a->jokers.jokers[1].edition, CARD_EDITION_COUNT);
    EXPECT_REFUSED(a->consumables.items[0].type, 7);
    EXPECT_REFUSED(a->consumables.items[0].tarot.type, TAROT_TYPE_COUNT);
    EXPECT_REFUSED(a->consumables.items[0].tarot.edition, CARD_EDITION_COUNT);
    EXPECT_REFUSED(a->consumables.items[1].planet.type, PLANET_TYPE_COUNT);
    EXPECT_REFUSED(a->consumables.items[1].planet.edition, -1);
    EXPECT_REFUSED(a->consumables.items[2].spectral.type, SPECTRAL_TYPE_COUNT);
    EXPECT_REFUSED(a->all_cards.cards[5].rank, CARD_RANK_COUNT);
    EXPECT_REFUSED(a->all_cards.cards[5].suit, 4);
    EXPECT_REFUSED(a->all_cards.cards[5].enhancement, CARD_ENHANCEMENT_COUNT);
    EXPECT_REFUSED(a->all_cards.cards[5].edition, CARD_EDITION_COUNT);
    EXPECT_REFUSED(a->all_cards.cards[5].seal, CARD_SEAL_PURPLE + 1);
    EXPECT_REFUSED(a->blind_tags[0].type, TAG_TYPE_COUNT);
    EXPECT_REFUSED(a->blind_tags[1].type, -1);
    EXPECT_REFUSED(a->active_tags[1].type, TAG_TYPE_COUNT);
    EXPECT_REFUSED(a->current_ante_voucher, VOUCHER_TYPE_COUNT);
    EXPECT_REFUSED(a->current_ante_voucher, -2);
    EXPECT_REFUSED(a->stats.most_played_poker_hand, GAME_POKER_HAND_COUNT);
    EXPECT_REFUSED(a->last_used_consumable_item_type, ITEM_TYPE_SPECTRAL + 1);
    EXPECT_REFUSED(a->last_used_consumable_tarot_planet_type, TAROT_TYPE_COUNT);

    // inactive consumable sub-records are not judged; "none" markers (-1) are legal
    a->consumables.items[0].planet.type = 200;
    a->current_ante_voucher = -1;
    a->last_used_consumable_item_type = -1;
    a->last_used_consumable_tarot_planet_type = -1;
    TEST_ASSERT(save_reload(a, &g_save_state_c));
    a->consumables.items[0].planet.type = 0;
    a->current_ante_voucher = 17;
    a->last_used_consumable_item_type = ITEM_TYPE_TAROT;
    a->last_used_consumable_tarot_planet_type = TAROT_TYPE_MOON;
}

// mid-round snapshot of an Endless boss blind: every boss effect, the hand and sticker/debuff state come back
static void test_live_round_endless_boss(void)
{
    struct GameState *a = &g_save_state_a, *b = &g_save_state_c;
    TEST_CASE();
    a->stage = GAME_STAGE_INGAME;
    a->sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    a->snapshot_live = true;
    a->endless = true;
    a->ante = 11;
    a->blind = 2;
    a->current_blinds[2].type = GAME_BLIND_OX;
    a->boss_rerolled_this_ante = true;
    a->score = 123456.5;
    a->current_hands = 2;
    a->current_discards = 1;
    a->hands_played_in_round = 2;
    a->discards_used_in_round = 3;
    a->poker_hands_played_this_round[GAME_POKER_HAND_PAIR] = 2;
    a->selected_cards_count = 2;
    a->current_poker_hand = GAME_POKER_HAND_PAIR;
    a->current_base_chips = 10;
    a->current_base_mult = 2;
    a->first_hand_drawn = true;
    a->sort_criteria = SORT_CRITERIA_SUIT;
    a->blind_state.triggered = true;
    a->blind_state.prepped = true;
    a->blind_state.manacle_active = true;
    a->blind_state.eye_hands_played_mask = 0x24;
    a->blind_state.mouth_only_hand = GAME_POKER_HAND_FLUSH;
    a->blind_state.ox_most_played_hand = GAME_POKER_HAND_PAIR;
    a->blind_state.discards_sub = 1;
    a->blind_state.hands_sub = 1;
    a->blind_state.chip_target_mult = 2.0;
    a->hand.card_count = 8;
    for (int i = 0; i < 8; i++) a->hand.cards[i] = &a->all_cards.cards[10 + i];
    a->all_cards.cards[12].debuffed = true;
    a->all_cards.cards[13].face_down = true;
    a->all_cards.cards[14].forced_selection = true;
    a->all_cards.cards[14].selected = true;
    a->jokers.jokers[0].debuffed = true;         // perished (tally 0)
    a->jokers.jokers[1].debuffed = true;         // eternal + rental, debuffed by the boss
    a->jokers.jokers[1].face_down = true;

    memset(b, 0, sizeof(*b));
    TEST_ASSERT(save_reload(a, b));
    TEST_ASSERT(b->snapshot_live && b->endless && b->boss_rerolled_this_ante);
    TEST_ASSERT_EQ_INT(b->ante, 11);
    TEST_ASSERT_EQ_INT(b->blind, 2);
    TEST_ASSERT_EQ_INT(b->current_blinds[2].type, GAME_BLIND_OX);
    TEST_ASSERT_EQ_DBL(b->score, 123456.5, 0);
    TEST_ASSERT(b->blind_state.triggered && b->blind_state.prepped && b->blind_state.manacle_active && !b->blind_state.disabled);
    TEST_ASSERT_EQ_INT((int)b->blind_state.eye_hands_played_mask, 0x24);
    TEST_ASSERT_EQ_INT(b->blind_state.mouth_only_hand, GAME_POKER_HAND_FLUSH);
    TEST_ASSERT_EQ_INT(b->blind_state.ox_most_played_hand, GAME_POKER_HAND_PAIR);
    TEST_ASSERT_EQ_DBL(b->blind_state.chip_target_mult, 2.0, 0);
    TEST_ASSERT(b->blind_state.boss_used[GAME_BLIND_HOOK]);
    TEST_ASSERT_EQ_INT(b->hand.card_count, 8);
    TEST_ASSERT(b->hand.cards[2] == &b->all_cards.cards[12] && b->hand.cards[2]->debuffed);
    TEST_ASSERT(b->all_cards.cards[13].face_down && b->all_cards.cards[14].forced_selection);
    TEST_ASSERT(b->jokers.jokers[1].debuffed && b->jokers.jokers[1].face_down);
    TEST_ASSERT(b->jokers.jokers[1].eternal && b->jokers.jokers[1].rental);
    TEST_ASSERT_EQ_INT(b->jokers.jokers[1].edition, CARD_EDITION_FOIL);

    // a live flag on a sub-stage that cannot be live is refused
    a->sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND + 1;
    TEST_ASSERT(!save_reload(a, b));
    a->sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
}

// mid-shop snapshot: stickers, editions and the perish tally of shop jokers and owned jokers survive
static void test_live_shop_joker_stickers(void)
{
    struct GameState *a = &g_save_state_a, *b = &g_save_state_c;
    TEST_CASE();
    a->stage = GAME_STAGE_SHOP;
    a->sub_stage = GAME_SUBSTAGE_SHOP_MAIN;
    a->snapshot_live = true;
    a->shop.total_items = 3;
    a->shop.item_count = 2;
    a->shop.rerolls = 2;
    memset(a->shop.items, 0, sizeof(a->shop.items));
    a->shop.items[0].type = ITEM_TYPE_JOKER;
    a->shop.items[0].available = true;
    struct Joker *sj = &a->shop.items[0].info.joker;
    sj->type = JOKER_TYPE_CAMPFIRE;
    sj->edition = CARD_EDITION_NEGATIVE;
    sj->perishable = true;
    sj->perish_tally = 5;
    sj->rental = true;
    sj->param1 = 175;
    sj->value = 9;
    a->shop.items[1].type = ITEM_TYPE_CARD;
    a->shop.items[1].free_override = true;
    a->shop.items[1].info.card.rank = CARD_RANK_JACK;
    a->shop.items[1].info.card.seal = CARD_SEAL_PURPLE;
    a->shop.items[1].info.card.edition = CARD_EDITION_POLYCHROME;
    a->shop.items[1].info.card.enhancement = CARD_ENHANCEMENT_WILD;
    a->shop.items[2].type = ITEM_TYPE_TAROT;
    a->shop.items[2].info.tarot.type = TAROT_TYPE_HERMIT;
    a->shop.total_boosters = 2;
    a->shop.booster_count = 1;
    a->shop.boosters[0].available = true;
    a->shop.boosters[0].booster.type = BOOSTER_PACK_TYPE_COUNT - 1;
    a->shop.boosters[0].booster.size = BOOSTER_PACK_SIZE_COUNT - 1;
    a->shop.boosters[0].booster.image = BOOSTER_PACK_MAX_IMAGES - 1;
    a->shop.total_vouchers = 1;
    a->shop.voucher_count = 1;
    a->shop.vouchers[0].available = true;
    a->shop.vouchers[0].type = 3;
    a->jokers.jokers[0].edition = CARD_EDITION_NEGATIVE;
    a->jokers.jokers[0].perish_tally = 2;
    a->jokers.jokers[0].debuffed = false;

    memset(b, 0, sizeof(*b));
    TEST_ASSERT(save_reload(a, b));
    const struct Joker *lj = &b->shop.items[0].info.joker;
    TEST_ASSERT_EQ_INT(lj->type, JOKER_TYPE_CAMPFIRE);
    TEST_ASSERT_EQ_INT(lj->edition, CARD_EDITION_NEGATIVE);
    TEST_ASSERT(lj->perishable && lj->rental && !lj->eternal && !lj->debuffed);
    TEST_ASSERT_EQ_INT(lj->perish_tally, 5);
    TEST_ASSERT_EQ_INT(lj->param1, 175);
    TEST_ASSERT(b->shop.items[1].free_override && !b->shop.items[1].available);
    TEST_ASSERT_EQ_INT(b->shop.items[1].info.card.seal, CARD_SEAL_PURPLE);
    TEST_ASSERT_EQ_INT(b->shop.items[1].info.card.edition, CARD_EDITION_POLYCHROME);
    TEST_ASSERT_EQ_INT(b->shop.boosters[0].booster.image, BOOSTER_PACK_MAX_IMAGES - 1);
    TEST_ASSERT_EQ_INT(b->jokers.jokers[0].edition, CARD_EDITION_NEGATIVE);
    TEST_ASSERT(b->jokers.jokers[0].perishable && !b->jokers.jokers[0].debuffed);
    TEST_ASSERT_EQ_INT(b->jokers.jokers[0].perish_tally, 2);

    // checkpoint (not live) of the same shop: an owned perished joker comes back debuffed from its tally
    a->snapshot_live = false;
    a->jokers.jokers[0].perish_tally = 0;
    a->jokers.jokers[0].debuffed = true;
    TEST_ASSERT(save_reload(a, b));
    TEST_ASSERT(!b->snapshot_live && b->jokers.jokers[0].debuffed);

    // a shop joker with an impossible edition is refused
    a->snapshot_live = true;
    sj->edition = CARD_EDITION_COUNT;
    TEST_ASSERT(!save_reload(a, b));
    sj->edition = CARD_EDITION_NEGATIVE;
    a->stage = GAME_STAGE_BLINDS;
    a->snapshot_live = false;
}

// scaling jokers keep growing from where they were saved (param1 value, param2 countdown / suit)
static void test_scaling_jokers_across_save(void)
{
    struct GameState *a = &g_save_state_a, *b = &g_save_state_c;
    TEST_CASE();
    int saved_count = a->jokers.joker_count;
    struct Joker saved[2] = { a->jokers.jokers[0], a->jokers.jokers[1] };
    memset(a->jokers.jokers, 0, 5 * sizeof(a->jokers.jokers[0]));
    a->jokers.joker_count = 5;
    struct Joker *castle = &a->jokers.jokers[0], *road = &a->jokers.jokers[1], *yorick = &a->jokers.jokers[2];
    struct Joker *constellation = &a->jokers.jokers[3], *campfire = &a->jokers.jokers[4];
    castle->type = JOKER_TYPE_CASTLE;               castle->param2 = CARD_SUIT_HEARTS;
    road->type = JOKER_TYPE_HIT_THE_ROAD;           road->param1 = 100;
    yorick->type = JOKER_TYPE_YORICK;               yorick->param1 = 100; yorick->param2 = 2;
    constellation->type = JOKER_TYPE_CONSTELLATION; constellation->param1 = 100;
    campfire->type = JOKER_TYPE_CAMPFIRE;           campfire->param1 = 100; campfire->rental = true;

    struct Card heart = { .rank = CARD_RANK_JACK, .suit = CARD_SUIT_HEARTS };
    struct Card spade = { .rank = 3, .suit = CARD_SUIT_SPADES };
    struct Card stone_jack = { .rank = CARD_RANK_JACK, .suit = CARD_SUIT_SPADES, .enhancement = CARD_ENHANCEMENT_STONE };
    struct Card debuffed_heart = { .rank = 2, .suit = CARD_SUIT_HEARTS, .debuffed = true };
    TEST_ASSERT(joker_on_card_discarded(castle, &heart, false));
    TEST_ASSERT(!joker_on_card_discarded(castle, &spade, false));
    TEST_ASSERT(!joker_on_card_discarded(castle, &debuffed_heart, false));
    TEST_ASSERT(joker_on_card_discarded(road, &heart, false));
    TEST_ASSERT(!joker_on_card_discarded(road, &stone_jack, false));
    TEST_ASSERT(!joker_on_card_discarded(road, &spade, false));
    TEST_ASSERT(!joker_on_card_discarded(yorick, &spade, false));          // countdown 2 -> 1
    TEST_ASSERT(joker_on_planet_used(constellation));
    TEST_ASSERT(!joker_on_planet_used(campfire));
    TEST_ASSERT(joker_on_card_sold(campfire));
    TEST_ASSERT_EQ_INT(castle->param1, 3);
    TEST_ASSERT_EQ_INT(road->param1, 150);
    TEST_ASSERT_EQ_INT(yorick->param2, 1);
    TEST_ASSERT_EQ_INT(constellation->param1, 110);
    TEST_ASSERT_EQ_INT(campfire->param1, 125);

    memset(b, 0, sizeof(*b));
    TEST_ASSERT(save_reload(a, b));
    struct Joker *l = b->jokers.jokers;
    TEST_ASSERT_EQ_INT(l[0].param1, 3);
    TEST_ASSERT_EQ_INT(l[0].param2, CARD_SUIT_HEARTS);
    TEST_ASSERT_EQ_INT(l[2].param2, 1);
    TEST_ASSERT(l[4].rental);

    // continue on the loaded copy
    TEST_ASSERT(joker_on_card_discarded(&l[2], &spade, false));          // 23rd discard: X+1, countdown restarts
    TEST_ASSERT_EQ_INT(l[2].param1, 200);
    TEST_ASSERT_EQ_INT(l[2].param2, 23);
    TEST_ASSERT(!joker_on_round_won(&l[4], false));                       // Campfire resets only on a boss
    TEST_ASSERT_EQ_INT(l[4].param1, 125);
    TEST_ASSERT(joker_on_round_won(&l[4], true));
    TEST_ASSERT_EQ_INT(l[4].param1, 100);
    TEST_ASSERT(joker_on_round_won(&l[1], false));                        // Hit the Road: every round
    TEST_ASSERT_EQ_INT(l[1].param1, 100);
    TEST_ASSERT(!joker_on_round_won(&l[1], false));                       // nothing to reset
    TEST_ASSERT(!joker_on_round_won(&l[3], true));                        // Constellation keeps its X mult
    l[3].debuffed = true;
    TEST_ASSERT(!joker_on_planet_used(&l[3]));
    TEST_ASSERT(!joker_on_round_won(&l[3], true));
    TEST_ASSERT_EQ_INT(l[3].param1, 110);

    a->jokers.joker_count = (uint16_t)saved_count;
    a->jokers.jokers[0] = saved[0];
    a->jokers.jokers[1] = saved[1];
}

// largest state the format allows fits the native container (SAVEPACK_MAX_RUN_SIZE) and round trips
static void test_worst_case_size(void)
{
    static struct GameState w;
    TEST_CASE();
    memset(&w, 0, sizeof(w));
    w.stage = GAME_STAGE_INGAME;
    w.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    w.snapshot_live = true;
    w.all_cards.card_count = MAX_CARDS;
    w.full_deck.card_count = MAX_CARDS;
    w.current_deck.card_count = MAX_CARDS;
    w.hand.card_count = MAX_CARDS;
    for (int i = 0; i < MAX_CARDS; i++)
    {
        w.all_cards.cards[i].rank = (uint8_t)(i % CARD_RANK_COUNT);
        w.full_deck.cards[i] = w.current_deck.cards[i] = w.hand.cards[i] = &w.all_cards.cards[i];
    }
    w.jokers.joker_count = MAX_JOKERS;
    w.consumables.item_count = MAX_CONSUMABLES;
    for (int i = 0; i < MAX_CONSUMABLES; i++) w.consumables.items[i].type = ITEM_TYPE_TAROT;
    w.active_tag_count = MAX_ACTIVE_TAGS;
    w.pending_tag_pack_count = MAX_PENDING_TAG_PACKS;
    size_t n = save_serialized_size(&w);
    printf("  worst-case run save: %u bytes (container limit %u)\n", (unsigned)n, (unsigned)SAVEPACK_MAX_RUN_SIZE);
    TEST_ASSERT(n <= SAVEPACK_MAX_RUN_SIZE);
    TEST_ASSERT(save_reload(&w, &g_save_state_c));
    TEST_ASSERT_EQ_INT(g_save_state_c.hand.card_count, MAX_CARDS);
}

int test_save(void)
{
    g_test_failures = 0;

    // ---------- build a representative run state ----------
    memset(&g_save_state_a, 0, sizeof(g_save_state_a));
    memset(&g_save_state_b, 0, sizeof(g_save_state_b));

    rng_set_seed("ROUNDTRIP");

    g_save_state_a.ante = 3;
    g_save_state_a.blind = GAME_BLIND_LARGE;
    g_save_state_a.round = 17;
    g_save_state_a.total_hands = 5;
    g_save_state_a.total_discards = 4;
    g_save_state_a.wealth = 42;
    g_save_state_a.joker_slots = 5;
    g_save_state_a.consumable_slots = 2;
    g_save_state_a.base_hand_size = 8;
    g_save_state_a.run_hand_size_modifier = -3;
    g_save_state_a.ectoplasm_uses = 2;
    g_save_state_a.double_tags = 3;
    g_save_state_a.blind_state.boss_used[GAME_BLIND_HOOK] = true;
    g_save_state_a.blind_state.boss_used[GAME_BLIND_FLINT] = true;
    g_save_state_a.ante_score_scaling = 1;
    g_save_state_a.stage = GAME_STAGE_BLINDS;
    g_save_state_a.sub_stage = GAME_SUBSTAGE_BLINDS_DEFAULT;

    for (int i = 0; i < GAME_POKER_HAND_COUNT; i++)
    {
        g_save_state_a.poker_hand_base_chips[i] = 40 + i;
        g_save_state_a.poker_hand_base_mult[i] = 4 + i;
        g_save_state_a.poker_hand_level[i] = 1 + (i % 3);
    }

    // jokers: one plain, one foil with a sell bonus
    g_save_state_a.jokers.joker_count = 2;
    g_save_state_a.jokers.negative_count = 1;
    g_save_state_a.jokers.jokers[0].type = JOKER_TYPE_JOKER;
    g_save_state_a.jokers.jokers[0].edition = CARD_EDITION_BASE;
    g_save_state_a.jokers.jokers[0].param1 = 7;
    g_save_state_a.jokers.jokers[0].value = 2;
    g_save_state_a.jokers.jokers[0].sell_bonus = 0;
    g_save_state_a.jokers.jokers[1].type = JOKER_TYPE_EGG;
    g_save_state_a.jokers.jokers[1].edition = CARD_EDITION_FOIL;
    g_save_state_a.jokers.jokers[1].param1 = 4;
    g_save_state_a.jokers.jokers[1].value = 4;
    g_save_state_a.jokers.jokers[1].sell_bonus = 6;

    // consumables
    g_save_state_a.consumables.item_count = 3;
    g_save_state_a.consumables.items[2].type = ITEM_TYPE_SPECTRAL;
    g_save_state_a.consumables.items[2].spectral.type = SPECTRAL_TYPE_CRYPTID;
    g_save_state_a.consumables.items[2].spectral.edition = CARD_EDITION_NEGATIVE;
    g_save_state_a.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_save_state_a.consumables.items[0].tarot.type = TAROT_TYPE_SUN;
    g_save_state_a.consumables.items[0].tarot.edition = 0;
    g_save_state_a.consumables.items[0].tarot.sell_bonus = 2;
    g_save_state_a.consumables.items[1].type = ITEM_TYPE_PLANET;
    g_save_state_a.consumables.items[1].planet.type = PLANET_TYPE_PLUTO;
    g_save_state_a.consumables.items[1].planet.edition = 1;
    g_save_state_a.consumables.items[1].planet.sell_bonus = 4;

    // 52-card deck
    g_save_state_a.all_cards.card_count = 52;
    int card_index = 0;
    for (int suit = 0; suit < 4; suit++)
    {
        for (int rank = 0; rank < 13; rank++)
        {
            struct Card *card = &g_save_state_a.all_cards.cards[card_index];
            card->rank = (uint8_t)rank;
            card->suit = (uint8_t)suit;
            card->enhancement = CARD_ENHANCEMENT_NONE;
            card->edition = CARD_EDITION_BASE;
            card->seal = CARD_SEAL_NONE;
            card->extra_chips = 0;
            card->selected = false;

            g_save_state_a.full_deck.cards[card_index] = card;
            card_index++;
        }
    }
    g_save_state_a.full_deck.card_count = 52;

    // mutate a couple of cards and shuffle the current deck
    g_save_state_a.all_cards.cards[0].enhancement = CARD_ENHANCEMENT_STEEL;
    g_save_state_a.all_cards.cards[1].seal = CARD_SEAL_GOLD;
    g_save_state_a.all_cards.cards[2].extra_chips = 30;
    g_save_state_a.all_cards.cards[3].edition = CARD_EDITION_POLYCHROME;
    g_save_state_a.all_cards.cards[4].played_this_ante = true;

    g_save_state_a.current_deck.card_count = 50;
    for (int i = 0; i < 50; i++)
    {
        g_save_state_a.current_deck.cards[i] = g_save_state_a.full_deck.cards[i + 2];
    }

    g_save_state_a.last_used_consumable_item_type = ITEM_TYPE_TAROT;
    g_save_state_a.last_used_consumable_tarot_planet_type = TAROT_TYPE_MOON;

    g_save_state_a.stats.cards_played = 123;
    g_save_state_a.stats.cards_discarded = 45;
    g_save_state_a.stats.max_score = 98765.5;
    g_save_state_a.stats.most_played_poker_hand = GAME_POKER_HAND_PAIR;
    g_save_state_a.stats.cards_purchased = 6;
    g_save_state_a.stats.times_rerolled = 9;
    g_save_state_a.stats.poker_hands_played[GAME_POKER_HAND_FLUSH] = 3;

    g_save_state_a.jokers.jokers[1].eternal = true;
    g_save_state_a.jokers.jokers[1].rental = true;
    g_save_state_a.jokers.jokers[0].perishable = true;
    g_save_state_a.jokers.jokers[0].perish_tally = 0;
    g_save_state_a.selected_deck = 13;
    g_save_state_a.selected_stake = 6;
    g_save_state_a.endless = true;
    g_save_state_a.boss_rerolled_this_ante = true;
    g_save_state_a.vouchers_owned[0] = true;
    g_save_state_a.vouchers_owned[31] = true;
    g_save_state_a.current_ante_voucher = 17;
    g_save_state_a.skips = 4;
    g_save_state_a.temp_hand_size_bonus = 3;
    g_save_state_a.blind_tags[0].type = 5;
    g_save_state_a.blind_tags[1].type = 9;
    g_save_state_a.blind_tags[1].orbital_hand = 7;
    g_save_state_a.active_tag_count = 2;
    g_save_state_a.active_tags[0].type = 11;
    g_save_state_a.active_tags[1].type = 4;
    g_save_state_a.active_tags[1].orbital_hand = 2;
    g_save_state_a.stats.hands_played_total = 31;
    g_save_state_a.stats.unused_discards_total = 12;

    g_save_state_a.shop.total_items = 3;
    g_save_state_a.shop.reroll_cost = 1;
    g_save_state_a.current_blinds[2].type = GAME_BLIND_HEAD;
    g_save_state_a.joker_pool_flags = 0x05;

    g_save_state_a.flush_five_enabled = true;
    g_save_state_a.flush_house_enabled = true;
    g_save_state_a.five_of_a_kind_enabled = false;

    // consume some rng so stream states are non-trivial
    (void)rng_next(RNG_STREAM_JOKER);
    (void)rng_next(RNG_STREAM_EVENT);
    (void)rng_range(RNG_STREAM_OTHER, 0, 999);

    // ---------- serialize / deserialize ----------
    size_t size = save_serialized_size(&g_save_state_a);
    TEST_ASSERT(size > 1000);

    unsigned char *buffer = malloc(size);
    TEST_ASSERT(buffer != NULL);
    if (buffer == NULL) return g_test_failures;

    TEST_ASSERT(save_serialize(&g_save_state_a, buffer, size));

    TEST_ASSERT(save_deserialize(&g_save_state_b, buffer, size));

    // ---------- verify the round trip ----------
    TEST_ASSERT_STR_EQ(rng_get_seed(), "ROUNDTRIP");
    TEST_ASSERT_EQ_INT(g_save_state_b.ante, 3);
    TEST_ASSERT_EQ_INT(g_save_state_b.blind, GAME_BLIND_LARGE);
    TEST_ASSERT_EQ_INT(g_save_state_b.round, 17);
    TEST_ASSERT_EQ_INT(g_save_state_b.total_hands, 5);
    TEST_ASSERT_EQ_INT(g_save_state_b.wealth, 42);
    TEST_ASSERT_EQ_INT(g_save_state_b.joker_slots, 5);
    TEST_ASSERT_EQ_INT(g_save_state_b.base_hand_size, 8);
    TEST_ASSERT_EQ_INT(g_save_state_b.run_hand_size_modifier, -3);
    TEST_ASSERT_EQ_INT(g_save_state_b.ectoplasm_uses, 2);
    TEST_ASSERT_EQ_INT(g_save_state_b.double_tags, 3);
    TEST_ASSERT(g_save_state_b.blind_state.boss_used[GAME_BLIND_HOOK]);
    TEST_ASSERT(g_save_state_b.blind_state.boss_used[GAME_BLIND_FLINT]);
    TEST_ASSERT(!g_save_state_b.blind_state.boss_used[GAME_BLIND_OX]);
    TEST_ASSERT_EQ_INT(g_save_state_b.ante_score_scaling, 1);
    TEST_ASSERT_EQ_INT(g_save_state_b.stage, GAME_STAGE_BLINDS);

    TEST_ASSERT_EQ_INT(g_save_state_b.poker_hand_base_chips[5], 45);
    TEST_ASSERT_EQ_INT(g_save_state_b.poker_hand_level[7], 1 + (7 % 3));

    TEST_ASSERT_EQ_INT(g_save_state_b.jokers.joker_count, 2);
    TEST_ASSERT_EQ_INT(g_save_state_b.jokers.negative_count, 1);
    TEST_ASSERT_EQ_INT(g_save_state_b.jokers.jokers[1].type, JOKER_TYPE_EGG);
    TEST_ASSERT_EQ_INT(g_save_state_b.jokers.jokers[1].edition, CARD_EDITION_FOIL);
    TEST_ASSERT_EQ_INT(g_save_state_b.jokers.jokers[1].param1, 4);
    TEST_ASSERT_EQ_INT(g_save_state_b.jokers.jokers[1].sell_bonus, 6);

    TEST_ASSERT_EQ_INT(g_save_state_b.consumables.item_count, 3);
    TEST_ASSERT_EQ_INT(g_save_state_b.consumables.items[2].type, ITEM_TYPE_SPECTRAL);
    TEST_ASSERT_EQ_INT(g_save_state_b.consumables.items[2].spectral.type, SPECTRAL_TYPE_CRYPTID);
    TEST_ASSERT_EQ_INT(g_save_state_b.consumables.items[2].spectral.edition, CARD_EDITION_NEGATIVE);
    TEST_ASSERT_EQ_INT(g_save_state_b.consumables.items[0].tarot.type, TAROT_TYPE_SUN);
    TEST_ASSERT_EQ_INT(g_save_state_b.consumables.items[0].tarot.sell_bonus, 2);
    TEST_ASSERT_EQ_INT(g_save_state_b.consumables.items[1].planet.type, PLANET_TYPE_PLUTO);
    TEST_ASSERT_EQ_INT(g_save_state_b.consumables.items[1].planet.edition, 1);
    TEST_ASSERT_EQ_INT(g_save_state_b.consumables.items[1].planet.sell_bonus, 4);

    TEST_ASSERT_EQ_INT(g_save_state_b.all_cards.card_count, 52);
    TEST_ASSERT_EQ_INT(g_save_state_b.all_cards.cards[0].enhancement, CARD_ENHANCEMENT_STEEL);
    TEST_ASSERT_EQ_INT(g_save_state_b.all_cards.cards[1].seal, CARD_SEAL_GOLD);
    TEST_ASSERT_EQ_INT(g_save_state_b.all_cards.cards[2].extra_chips, 30);
    TEST_ASSERT_EQ_INT(g_save_state_b.all_cards.cards[3].edition, CARD_EDITION_POLYCHROME);
    TEST_ASSERT(g_save_state_b.all_cards.cards[4].played_this_ante);
    TEST_ASSERT(!g_save_state_b.all_cards.cards[5].played_this_ante);

    // deck pointers rebuilt to the same cards
    TEST_ASSERT_EQ_INT(g_save_state_b.full_deck.card_count, 52);
    TEST_ASSERT(g_save_state_b.full_deck.cards[10] == &g_save_state_b.all_cards.cards[10]);
    TEST_ASSERT_EQ_INT(g_save_state_b.current_deck.card_count, 50);
    TEST_ASSERT(g_save_state_b.current_deck.cards[0] == &g_save_state_b.all_cards.cards[2]);

    TEST_ASSERT_EQ_INT(g_save_state_b.last_used_consumable_tarot_planet_type, TAROT_TYPE_MOON);
    TEST_ASSERT_EQ_INT(g_save_state_b.stats.cards_played, 123);
    TEST_ASSERT_EQ_DBL(g_save_state_b.stats.max_score, 98765.5, 1e-9);
    TEST_ASSERT_EQ_INT(g_save_state_b.stats.poker_hands_played[GAME_POKER_HAND_FLUSH], 3);
    TEST_ASSERT(g_save_state_b.flush_five_enabled);
    TEST_ASSERT(!g_save_state_b.five_of_a_kind_enabled);

    // v4: stickers, deck/stake, endless, vouchers, tags, skips
    TEST_ASSERT(g_save_state_b.jokers.jokers[1].eternal);
    TEST_ASSERT(g_save_state_b.jokers.jokers[1].rental);
    TEST_ASSERT(!g_save_state_b.jokers.jokers[1].perishable);
    TEST_ASSERT(g_save_state_b.jokers.jokers[0].perishable);
    TEST_ASSERT_EQ_INT(g_save_state_b.jokers.jokers[0].perish_tally, 0);
    TEST_ASSERT(g_save_state_b.jokers.jokers[0].debuffed);
    TEST_ASSERT_EQ_INT(g_save_state_b.selected_deck, 13);
    TEST_ASSERT_EQ_INT(g_save_state_b.selected_stake, 6);
    TEST_ASSERT(g_save_state_b.endless);
    TEST_ASSERT(g_save_state_b.boss_rerolled_this_ante);
    TEST_ASSERT(g_save_state_b.vouchers_owned[0]);
    TEST_ASSERT(g_save_state_b.vouchers_owned[31]);
    TEST_ASSERT(!g_save_state_b.vouchers_owned[1]);
    TEST_ASSERT_EQ_INT(g_save_state_b.current_ante_voucher, 17);
    TEST_ASSERT_EQ_INT(g_save_state_b.skips, 4);
    TEST_ASSERT_EQ_INT(g_save_state_b.temp_hand_size_bonus, 3);
    TEST_ASSERT_EQ_INT(g_save_state_b.blind_tags[0].type, 5);
    TEST_ASSERT_EQ_INT(g_save_state_b.blind_tags[1].type, 9);
    TEST_ASSERT_EQ_INT(g_save_state_b.blind_tags[1].orbital_hand, 7);
    TEST_ASSERT_EQ_INT(g_save_state_b.active_tag_count, 2);
    TEST_ASSERT_EQ_INT(g_save_state_b.active_tags[0].type, 11);
    TEST_ASSERT_EQ_INT(g_save_state_b.active_tags[1].orbital_hand, 2);
    TEST_ASSERT_EQ_INT(g_save_state_b.stats.hands_played_total, 31);
    TEST_ASSERT_EQ_INT(g_save_state_b.stats.unused_discards_total, 12);

    // v5: shop sizing, boss blind of the ante, gated joker pool flags
    TEST_ASSERT_EQ_INT(g_save_state_b.shop.total_items, 3);
    TEST_ASSERT_EQ_INT(g_save_state_b.shop.reroll_cost, 1);
    TEST_ASSERT_EQ_INT(g_save_state_b.current_blinds[2].type, GAME_BLIND_HEAD);
    TEST_ASSERT_EQ_INT(g_save_state_b.joker_pool_flags, 0x05);

    // rng continues identically after load: capture the post-serialize draws,
    // then re-load (which restores stream state to serialize time) and repeat
    uint64_t expected_joker_next = rng_next(RNG_STREAM_JOKER);
    uint64_t expected_event_next = rng_next(RNG_STREAM_EVENT);
    TEST_ASSERT(save_deserialize(&g_save_state_b, buffer, size));
    TEST_ASSERT_EQ_INT((int)rng_next(RNG_STREAM_JOKER), (int)expected_joker_next);
    TEST_ASSERT_EQ_INT((int)rng_next(RNG_STREAM_EVENT), (int)expected_event_next);

    // ---------- corruption detection ----------
    // bad magic
    {
        unsigned char *bad = malloc(size);
        memcpy(bad, buffer, size);
        bad[0] = 'X';
        TEST_ASSERT(!save_deserialize(&g_save_state_b, bad, size));
        free(bad);
    }
    // bad version
    {
        unsigned char *bad = malloc(size);
        memcpy(bad, buffer, size);
        bad[8] = 0xFF; bad[9] = 0xFF; bad[10] = 0xFF; bad[11] = 0xFF;
        TEST_ASSERT(!save_deserialize(&g_save_state_b, bad, size));
        free(bad);
    }
    // previous version is refused (Continue is simply unavailable)
    {
        unsigned char *old = malloc(size);
        memcpy(old, buffer, size);
        old[8] = SAVE_VERSION - 1; old[9] = old[10] = old[11] = 0;
        TEST_ASSERT(!save_deserialize(&g_save_state_b, old, size));
        free(old);
    }
    // valid checksum but out-of-range stage: still refused, never indexes out of bounds
    {
        unsigned char *bad = malloc(size);
        memcpy(bad, buffer, size);
        size_t stage_offset = 8 + 4 + 16 + 8 * RNG_STREAM_COUNT + 4;   // payload start + seed + rng + ante -> blind
        bad[stage_offset] = 9;
        uint32_t sum = save_checksum(bad + 12, size - 12 - 4);
        for (int i = 0; i < 4; i++) bad[size - 4 + i] = (unsigned char)(sum >> (8 * i));
        TEST_ASSERT(!save_deserialize(&g_save_state_b, bad, size));
        free(bad);
    }
    // empty and tiny buffers
    TEST_ASSERT(!save_deserialize(&g_save_state_b, buffer, 0));
    TEST_ASSERT(!save_deserialize(&g_save_state_b, buffer, 15));

    // corrupted payload (checksum must catch it)
    {
        unsigned char *bad = malloc(size);
        memcpy(bad, buffer, size);
        bad[100] ^= 0x5A;
        TEST_ASSERT(!save_deserialize(&g_save_state_b, bad, size));
        free(bad);
    }
    // truncated buffer
    TEST_ASSERT(!save_deserialize(&g_save_state_b, buffer, size / 2));

    // buffer too small to serialize
    TEST_ASSERT(!save_serialize(&g_save_state_a, buffer, 64));

    free(buffer);

    // ---------- file round trip ----------
    {
        const char *path = "tests_save_tmp.dat";
        TEST_ASSERT(save_game_state_to_file(&g_save_state_a, path));

        memset(&g_save_state_b, 0, sizeof(g_save_state_b));
        TEST_ASSERT(save_load_game_state_from_file(&g_save_state_b, path));
        TEST_ASSERT_EQ_INT(g_save_state_b.ante, 3);
        TEST_ASSERT_EQ_INT(g_save_state_b.jokers.jokers[1].sell_bonus, 6);
        remove(path);
    }

    // ---------- native savedata container packing & migration ----------
    {
        TEST_CASE();
        // Alignment helper
        TEST_ASSERT_EQ_INT((int)save_pack_aligned_size(0), 64);
        TEST_ASSERT_EQ_INT((int)save_pack_aligned_size(1), 64);
        TEST_ASSERT_EQ_INT((int)save_pack_aligned_size(64), 64);
        TEST_ASSERT_EQ_INT((int)save_pack_aligned_size(65), 128);

        // Encode/decode both profile and run payloads (with trailing 64-byte padding)
        struct Profile prof_in, prof_out;
        profile_init(&prof_in);
        profile_record_run(&prof_in, true, 8, 2);
        profile_record_run(&prof_in, false, 5, 3);

        uint8_t prof_buf[PROFILE_FILE_SIZE];
        TEST_ASSERT(profile_serialize(&prof_in, prof_buf, sizeof(prof_buf)));

        size_t run_size = save_serialized_size(&g_save_state_a);
        uint8_t *run_buf = malloc(run_size);
        TEST_ASSERT(run_buf != NULL);
        TEST_ASSERT(save_serialize(&g_save_state_a, run_buf, run_size));

        size_t packed_size = save_pack_size(sizeof(prof_buf), run_size);
        size_t aligned_cap = save_pack_aligned_size(packed_size);
        uint8_t *packed = calloc(1, aligned_cap);
        TEST_ASSERT(packed != NULL);

        size_t written = 0;
        TEST_ASSERT(save_pack_encode(true, prof_buf, sizeof(prof_buf),
                                     true, run_buf, run_size,
                                     packed, aligned_cap, &written));
        TEST_ASSERT_EQ_INT((int)written, (int)packed_size);

        struct SavePackView view;
        // Decode with trailing zero padding (simulating 64-byte aligned PSP savedata buffer)
        TEST_ASSERT(save_pack_decode(packed, aligned_cap, &view));
        TEST_ASSERT(view.has_profile);
        TEST_ASSERT(view.has_run);
        TEST_ASSERT_EQ_INT((int)view.profile_len, PROFILE_FILE_SIZE);
        TEST_ASSERT_EQ_INT((int)view.run_len, (int)run_size);
        TEST_ASSERT(save_pack_has_valid_run_header(view.run_data, view.run_len));

        TEST_ASSERT(profile_deserialize(&prof_out, view.profile_data, view.profile_len));
        TEST_ASSERT_EQ_INT((int)prof_out.runs, 2);
        TEST_ASSERT_EQ_INT((int)prof_out.wins, 1);
        TEST_ASSERT_EQ_INT((int)prof_out.best_ante, 8);
        TEST_ASSERT_EQ_INT((int)prof_out.stake_unlocked, 3);

        memset(&g_save_state_b, 0, sizeof(g_save_state_b));
        TEST_ASSERT(save_deserialize(&g_save_state_b, view.run_data, view.run_len));
        TEST_ASSERT_EQ_INT(g_save_state_b.ante, 3);
        TEST_ASSERT_EQ_INT(g_save_state_b.wealth, 42);

        // Profile-only container (after run deleted)
        uint8_t prof_only[128];
        size_t prof_only_len = 0;
        TEST_ASSERT(save_pack_encode(true, prof_buf, sizeof(prof_buf), false, NULL, 0,
                                     prof_only, sizeof(prof_only), &prof_only_len));
        TEST_ASSERT(save_pack_decode(prof_only, prof_only_len, &view));
        TEST_ASSERT(view.has_profile);
        TEST_ASSERT(!view.has_run);
        TEST_ASSERT(view.run_data == NULL);

        // Run-only container (no profile)
        uint8_t *run_only = malloc(save_pack_size(0, run_size));
        TEST_ASSERT(run_only != NULL);
        TEST_ASSERT(save_pack_encode(false, NULL, 0, true, run_buf, run_size,
                                     run_only, save_pack_size(0, run_size), NULL));
        TEST_ASSERT(save_pack_decode(run_only, save_pack_size(0, run_size), &view));
        TEST_ASSERT(!view.has_profile);
        TEST_ASSERT(view.has_run);
        free(run_only);

        // Encode validation errors
        TEST_ASSERT(!save_pack_encode(true, prof_buf, sizeof(prof_buf), false, NULL, 0, NULL, 128, NULL));
        TEST_ASSERT(!save_pack_encode(true, NULL, sizeof(prof_buf), false, NULL, 0, prof_only, sizeof(prof_only), NULL));
        TEST_ASSERT(!save_pack_encode(true, prof_buf, 8, false, NULL, 0, prof_only, sizeof(prof_only), NULL));
        TEST_ASSERT(!save_pack_encode(false, prof_buf, 4, false, NULL, 0, prof_only, sizeof(prof_only), NULL));
        TEST_ASSERT(!save_pack_encode(false, NULL, 0, true, NULL, 10, prof_only, sizeof(prof_only), NULL));
        TEST_ASSERT(!save_pack_encode(false, NULL, 0, true, run_buf, 0, prof_only, sizeof(prof_only), NULL));
        TEST_ASSERT(!save_pack_encode(false, NULL, 0, true, run_buf, SAVEPACK_MAX_RUN_SIZE + 1, prof_only, sizeof(prof_only), NULL));
        TEST_ASSERT(!save_pack_encode(false, NULL, 0, false, run_buf, 4, prof_only, sizeof(prof_only), NULL));
        TEST_ASSERT(!save_pack_encode(true, prof_buf, sizeof(prof_buf), false, NULL, 0, prof_only, 16, NULL));

        // Decode corruption & error paths
        TEST_ASSERT(!save_pack_decode(NULL, aligned_cap, &view));
        TEST_ASSERT(!save_pack_decode(packed, aligned_cap, NULL));
        TEST_ASSERT(!save_pack_decode(packed, 10, &view));
        // Bad magic
        packed[0] ^= 0xFF;
        TEST_ASSERT(!save_pack_decode(packed, aligned_cap, &view));
        packed[0] ^= 0xFF;
        // Bad version
        packed[8] = 99;
        TEST_ASSERT(!save_pack_decode(packed, aligned_cap, &view));
        packed[8] = SAVEPACK_VERSION;
        // Bad checksum
        packed[SAVEPACK_HEADER_SIZE] ^= 0x01;
        TEST_ASSERT(!save_pack_decode(packed, aligned_cap, &view));
        packed[SAVEPACK_HEADER_SIZE] ^= 0x01;
        // Truncated buffer
        TEST_ASSERT(!save_pack_decode(packed, packed_size - 1, &view));
        // Bad profile_len / run_len combinations in header
        packed[16] = 1; // has_profile=true, profile_len != PROFILE_FILE_SIZE
        TEST_ASSERT(!save_pack_decode(packed, aligned_cap, &view));
        packed[12] = 0; // has_profile=false, profile_len != 0
        TEST_ASSERT(!save_pack_decode(packed, aligned_cap, &view));
        packed[16] = 0; // has_run=false, run_len != 0
        TEST_ASSERT(!save_pack_decode(packed, aligned_cap, &view));
        packed[12] = SAVEPACK_FLAG_HAS_RUN;
        packed[20] = 0; packed[21] = 0; packed[22] = 0; packed[23] = 0; // has_run=true, run_len == 0
        TEST_ASSERT(!save_pack_decode(packed, aligned_cap, &view));

        // Run header helper
        TEST_ASSERT(!save_pack_has_valid_run_header(NULL, 12));
        TEST_ASSERT(!save_pack_has_valid_run_header(run_buf, 8));
        uint8_t bad_head[12];
        memcpy(bad_head, run_buf, 12);
        bad_head[0] = 'Z';
        TEST_ASSERT(!save_pack_has_valid_run_header(bad_head, 12));
        memcpy(bad_head, run_buf, 12);
        bad_head[8] = 0;
        TEST_ASSERT(!save_pack_has_valid_run_header(bad_head, 12));

        // SFO detail formatting
        char detail[128];
        save_pack_format_detail(true, 4, 9, 25, 3, 1, detail, sizeof(detail));
        TEST_ASSERT_STR_EQ(detail, "Ante 4, Round 9 ($25) | Wins: 1");
        save_pack_format_detail(true, 1, 0, 0, 3, 2, detail, sizeof(detail));
        TEST_ASSERT_STR_EQ(detail, "Run Checkpoint | Wins: 2");
        save_pack_format_detail(false, 0, 0, 0, 5, 2, detail, sizeof(detail));
        TEST_ASSERT_STR_EQ(detail, "Profile | Runs: 5, Wins: 2");
        save_pack_format_detail(false, 0, 0, 0, 0, 0, NULL, 0);

        // Migration decision table
        TEST_ASSERT_EQ_INT(save_pack_decide_migration(SAVE_NATIVE_OK, false, false), SAVE_MIGRATE_USE_NATIVE);
        TEST_ASSERT_EQ_INT(save_pack_decide_migration(SAVE_NATIVE_OK, true, true), SAVE_MIGRATE_USE_NATIVE);
        TEST_ASSERT_EQ_INT(save_pack_decide_migration(SAVE_NATIVE_NO_DATA, true, false), SAVE_MIGRATE_FROM_LEGACY);
        TEST_ASSERT_EQ_INT(save_pack_decide_migration(SAVE_NATIVE_NO_DATA, false, true), SAVE_MIGRATE_FROM_LEGACY);
        TEST_ASSERT_EQ_INT(save_pack_decide_migration(SAVE_NATIVE_NO_DATA, true, true), SAVE_MIGRATE_FROM_LEGACY);
        TEST_ASSERT_EQ_INT(save_pack_decide_migration(SAVE_NATIVE_NO_DATA, false, false), SAVE_MIGRATE_FRESH_NATIVE);
        TEST_ASSERT_EQ_INT(save_pack_decide_migration(SAVE_NATIVE_ERROR, true, true), SAVE_MIGRATE_FALLBACK_LEGACY);
        TEST_ASSERT_EQ_INT(save_pack_decide_migration(SAVE_NATIVE_ERROR, false, false), SAVE_MIGRATE_FALLBACK_LEGACY);

        // Stale marker: legacy snapshot wins over a readable native copy only when it has a profile
        TEST_ASSERT_EQ_INT(save_pack_apply_stale_marker(SAVE_NATIVE_OK, true, true), SAVE_NATIVE_NO_DATA);
        TEST_ASSERT_EQ_INT(save_pack_apply_stale_marker(SAVE_NATIVE_OK, true, false), SAVE_NATIVE_OK);
        TEST_ASSERT_EQ_INT(save_pack_apply_stale_marker(SAVE_NATIVE_OK, false, true), SAVE_NATIVE_OK);
        TEST_ASSERT_EQ_INT(save_pack_apply_stale_marker(SAVE_NATIVE_ERROR, true, true), SAVE_NATIVE_ERROR);
        TEST_ASSERT_EQ_INT(save_pack_apply_stale_marker(SAVE_NATIVE_NO_DATA, true, true), SAVE_NATIVE_NO_DATA);
        TEST_ASSERT_EQ_INT(save_pack_decide_migration(
            save_pack_apply_stale_marker(SAVE_NATIVE_OK, true, true), true, false), SAVE_MIGRATE_FROM_LEGACY);

        // Legacy file deletion policy (old files stay untouched unless pure fallback)
        TEST_ASSERT(!save_pack_should_delete_legacy_file(true, false));
        TEST_ASSERT(!save_pack_should_delete_legacy_file(true, true));
        TEST_ASSERT(!save_pack_should_delete_legacy_file(false, true));
        TEST_ASSERT(save_pack_should_delete_legacy_file(false, false));

        free(packed);
        free(run_buf);
    }

    // Profile slots
    {
        TEST_ASSERT_EQ_INT(SAVEPACK_SLOT_COUNT, 3);
        TEST_ASSERT_EQ_INT(save_slot_clamp(-5), 0);
        TEST_ASSERT_EQ_INT(save_slot_clamp(1), 1);
        TEST_ASSERT_EQ_INT(save_slot_clamp(2), 2);
        TEST_ASSERT_EQ_INT(save_slot_clamp(3), 2);
        TEST_ASSERT(strcmp(save_slot_name(0), "0000") == 0);
        TEST_ASSERT(strcmp(save_slot_name(1), "0001") == 0);
        TEST_ASSERT(strcmp(save_slot_name(2), "0002") == 0);
        TEST_ASSERT(strcmp(save_slot_name(99), "0002") == 0);

        char name[24];
        save_slot_legacy_name(0, "save", "dat", name, sizeof(name));
        TEST_ASSERT(strcmp(name, "save.dat") == 0);            // P1 keeps the pre-slot file names
        save_slot_legacy_name(1, "profile", "dat", name, sizeof(name));
        TEST_ASSERT(strcmp(name, "profile1.dat") == 0);
        save_slot_legacy_name(2, "native", "stale", name, sizeof(name));
        TEST_ASSERT(strcmp(name, "native2.stale") == 0);
        save_slot_legacy_name(1, "save", "dat", name, 5);      // truncates, stays terminated
        TEST_ASSERT(strlen(name) == 4);

        for (int slot = 0; slot < SAVEPACK_SLOT_COUNT; slot++)
        {
            uint8_t b = save_slot_encode(slot);
            TEST_ASSERT_EQ_INT(save_slot_parse(&b, 1), slot);
        }
        const uint8_t bad[] = { '7' }, junk[] = { 'x' };
        TEST_ASSERT_EQ_INT(save_slot_parse(bad, 1), 0);
        TEST_ASSERT_EQ_INT(save_slot_parse(junk, 1), 0);
        TEST_ASSERT_EQ_INT(save_slot_parse(bad, 0), 0);
        TEST_ASSERT_EQ_INT(save_slot_parse(NULL, 1), 0);
    }

    test_core_field_bounds();
    test_live_round_endless_boss();
    test_live_shop_joker_stickers();
    test_scaling_jokers_across_save();
    test_worst_case_size();

    if (g_test_failures == 0) printf("test_save: OK\n");
    return g_test_failures;
}
