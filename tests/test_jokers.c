// tests/test_jokers.c — Blueprint/Brainstorm copy rules + pure joker trigger
// conditions for all newly implemented jokers (core/jokers.c).

#include "tests.h"
#include "../src/core/jokers.h"
#include "../src/core/rng.h"

static struct Card g_cards[8];
static struct Card *g_refs[8];
static struct GameState g_joker_state;

static int set_cards(const int suits[], const int enhancements[], int count)
{
    for (int i = 0; i < count; i++)
    {
        memset(&g_cards[i], 0, sizeof(g_cards[i]));
        g_cards[i].rank = CARD_RANK_7;
        g_cards[i].suit = (uint8_t)suits[i];
        g_cards[i].enhancement = (uint8_t)(enhancements ? enhancements[i] : CARD_ENHANCEMENT_NONE);
        g_refs[i] = &g_cards[i];
    }
    return count;
}

static struct Joker make_joker(int type, int param1)
{
    struct Joker j;
    memset(&j, 0, sizeof(j));
    j.type = (uint8_t)type;
    j.param1 = param1;
    return j;
}

int test_jokers(void)
{
    g_test_failures = 0;
    const int H = CARD_SUIT_HEARTS, C = CARD_SUIT_CLUBS, D = CARD_SUIT_DIAMONDS, S = CARD_SUIT_SPADES;
    const int N = CARD_ENHANCEMENT_NONE, W = CARD_ENHANCEMENT_WILD, ST = CARD_ENHANCEMENT_STONE;

    // ---------- Blackboard ----------
    {
        int n = set_cards((int[]){ S, C, S }, NULL, 3);
        TEST_ASSERT(joker_blackboard_active(g_refs, n, false));
        n = set_cards((int[]){ S, C, H }, NULL, 3);
        TEST_ASSERT(!joker_blackboard_active(g_refs, n, false));
        n = set_cards((int[]){ S, C, H }, (int[]){ N, N, W }, 3);
        TEST_ASSERT(joker_blackboard_active(g_refs, n, false));
        n = set_cards((int[]){ S, C }, (int[]){ N, ST }, 2);
        TEST_ASSERT(!joker_blackboard_active(g_refs, n, false));
        TEST_ASSERT(joker_blackboard_active(g_refs, 0, false));
        n = set_cards((int[]){ D }, NULL, 1);
        TEST_ASSERT(!joker_blackboard_active(g_refs, n, true));
    }

    // ---------- Flower Pot ----------
    {
        int n = set_cards((int[]){ H, D, S, C }, NULL, 4);
        TEST_ASSERT(joker_flower_pot_active(g_refs, n, false));
        g_cards[0].debuffed = true;
        TEST_ASSERT(!joker_flower_pot_active(g_refs, n, false));     // debuffed Heart doesn't count
        n = set_cards((int[]){ H, D, S, S }, NULL, 4);
        TEST_ASSERT(!joker_flower_pot_active(g_refs, n, false));
        n = set_cards((int[]){ H, D, S, H }, (int[]){ N, N, N, W }, 4);
        TEST_ASSERT(joker_flower_pot_active(g_refs, n, false));
        n = set_cards((int[]){ H, H, S, S }, NULL, 4);
        TEST_ASSERT(joker_flower_pot_active(g_refs, n, true));
        n = set_cards((int[]){ H, H, S }, NULL, 3);
        TEST_ASSERT(!joker_flower_pot_active(g_refs, n, true));
    }

    // ---------- Seeing Double ----------
    {
        int n = set_cards((int[]){ C, H }, NULL, 2);
        TEST_ASSERT(joker_seeing_double_active(g_refs, n, false));
        g_cards[0].debuffed = true;
        TEST_ASSERT(!joker_seeing_double_active(g_refs, n, false));  // debuffed Club doesn't count
        n = set_cards((int[]){ C, C, C }, NULL, 3);
        TEST_ASSERT(!joker_seeing_double_active(g_refs, n, false));
        n = set_cards((int[]){ H, H }, (int[]){ N, W }, 2);
        TEST_ASSERT(joker_seeing_double_active(g_refs, n, false));
        n = set_cards((int[]){ C, H }, (int[]){ W, N }, 2);
        TEST_ASSERT(joker_seeing_double_active(g_refs, n, false));
        n = set_cards((int[]){ H, D }, NULL, 2);
        TEST_ASSERT(!joker_seeing_double_active(g_refs, n, false));
        n = set_cards((int[]){ S }, NULL, 1);
        TEST_ASSERT(joker_seeing_double_active(g_refs, n, true));
        n = set_cards((int[]){ C, H }, (int[]){ N, ST }, 2);
        TEST_ASSERT(!joker_seeing_double_active(g_refs, n, false));
    }

    // ---------- Bootstraps ----------
    TEST_ASSERT_EQ_INT(joker_bootstraps_mult(4), 0);
    TEST_ASSERT_EQ_INT(joker_bootstraps_mult(5), 2);
    TEST_ASSERT_EQ_INT(joker_bootstraps_mult(14), 4);
    TEST_ASSERT_EQ_INT(joker_bootstraps_mult(-7), 0);

    // ---------- Blueprint / Brainstorm compatibility & chain termination ----------
    {
        // Exact vanilla incompat count = 29
        int incompat_count = 0;
        for (int t = 0; t < JOKER_TYPE_COUNT; t++)
        {
            if (!joker_is_blueprint_compatible(t)) incompat_count++;
        }
        TEST_ASSERT_EQ_INT(incompat_count, 29);

        // Spot check compatible vs incompatible
        TEST_ASSERT(joker_is_blueprint_compatible(JOKER_TYPE_JOKER));
        TEST_ASSERT(joker_is_blueprint_compatible(JOKER_TYPE_BASEBALL_CARD));
        TEST_ASSERT(joker_is_blueprint_compatible(JOKER_TYPE_BURNT_JOKER));
        TEST_ASSERT(joker_is_blueprint_compatible(JOKER_TYPE_CARD_SHARP));
        TEST_ASSERT(joker_is_blueprint_compatible(JOKER_TYPE_CARTOMANCER));
        TEST_ASSERT(joker_is_blueprint_compatible(JOKER_TYPE_CERTIFICATE));
        TEST_ASSERT(joker_is_blueprint_compatible(JOKER_TYPE_FLASH_CARD));
        TEST_ASSERT(joker_is_blueprint_compatible(JOKER_TYPE_HALLUCINATION));
        TEST_ASSERT(joker_is_blueprint_compatible(JOKER_TYPE_MATADOR));
        TEST_ASSERT(joker_is_blueprint_compatible(JOKER_TYPE_PARKEO));
        TEST_ASSERT(joker_is_blueprint_compatible(JOKER_TYPE_RAMEN));
        TEST_ASSERT(joker_is_blueprint_compatible(JOKER_TYPE_RESERVED_PARKING));
        TEST_ASSERT(joker_is_blueprint_compatible(JOKER_TYPE_BLUEPRINT));
        TEST_ASSERT(joker_is_blueprint_compatible(JOKER_TYPE_BRAINSTORM));

        TEST_ASSERT(!joker_is_blueprint_compatible(JOKER_TYPE_EGG));
        TEST_ASSERT(!joker_is_blueprint_compatible(JOKER_TYPE_GIFT_CARD));
        TEST_ASSERT(!joker_is_blueprint_compatible(JOKER_TYPE_TURTLE_BEAN));
        TEST_ASSERT(!joker_is_blueprint_compatible(JOKER_TYPE_MR_BONES));
        TEST_ASSERT(!joker_is_blueprint_compatible(JOKER_TYPE_SHOWMAN));
        TEST_ASSERT(!joker_is_blueprint_compatible(JOKER_TYPE_SIXTH_SENSE));
        TEST_ASSERT(!joker_is_blueprint_compatible(JOKER_TYPE_TRADING_CARD));
        TEST_ASSERT(!joker_is_blueprint_compatible(JOKER_TYPE_ASTRONOMER));
        TEST_ASSERT(!joker_is_blueprint_compatible(JOKER_TYPE_CHICOT));
        TEST_ASSERT(!joker_is_blueprint_compatible(JOKER_TYPE_FOUR_FINGERS));
        TEST_ASSERT(!joker_is_blueprint_compatible(JOKER_TYPE_GOLDEN_JOKER));

        // Blueprint chain: [BP, BP, Joker] -> all resolve to 2
        struct Joker row1[3] = {
            make_joker(JOKER_TYPE_BLUEPRINT, 0),
            make_joker(JOKER_TYPE_BLUEPRINT, 0),
            make_joker(JOKER_TYPE_JOKER, 0)
        };
        TEST_ASSERT_EQ_INT(joker_resolve_copy_index(row1, 3, 0), 2);
        TEST_ASSERT_EQ_INT(joker_resolve_copy_index(row1, 3, 1), 2);
        TEST_ASSERT_EQ_INT(joker_resolve_copy_index(row1, 3, 2), 2);
        TEST_ASSERT(joker_is_copy_compatible(row1, 3, 0));

        // Blueprint at rightmost slot -> -1
        struct Joker row2[2] = {
            make_joker(JOKER_TYPE_JOKER, 0),
            make_joker(JOKER_TYPE_BLUEPRINT, 0)
        };
        TEST_ASSERT_EQ_INT(joker_resolve_copy_index(row2, 2, 1), -1);
        TEST_ASSERT(!joker_is_copy_compatible(row2, 2, 1));

        // Brainstorm at leftmost slot -> -1
        struct Joker row3[2] = {
            make_joker(JOKER_TYPE_BRAINSTORM, 0),
            make_joker(JOKER_TYPE_JOKER, 0)
        };
        TEST_ASSERT_EQ_INT(joker_resolve_copy_index(row3, 2, 0), -1);
        TEST_ASSERT(!joker_is_copy_compatible(row3, 2, 0));

        // Cycle: [BP, BS] -> both terminate and return -1
        struct Joker cyc1[2] = {
            make_joker(JOKER_TYPE_BLUEPRINT, 0),
            make_joker(JOKER_TYPE_BRAINSTORM, 0)
        };
        TEST_ASSERT_EQ_INT(joker_resolve_copy_index(cyc1, 2, 0), -1);
        TEST_ASSERT_EQ_INT(joker_resolve_copy_index(cyc1, 2, 1), -1);

        // Cycle: [BP, BP, BS] -> all three loop and return -1
        struct Joker cyc2[3] = {
            make_joker(JOKER_TYPE_BLUEPRINT, 0),
            make_joker(JOKER_TYPE_BLUEPRINT, 0),
            make_joker(JOKER_TYPE_BRAINSTORM, 0)
        };
        TEST_ASSERT_EQ_INT(joker_resolve_copy_index(cyc2, 3, 0), -1);
        TEST_ASSERT_EQ_INT(joker_resolve_copy_index(cyc2, 3, 1), -1);
        TEST_ASSERT_EQ_INT(joker_resolve_copy_index(cyc2, 3, 2), -1);

        // Valid mixed chain: [Joker, BP, BS] -> BP -> BS -> Joker (slot 0)
        struct Joker mix[3] = {
            make_joker(JOKER_TYPE_JOKER, 0),
            make_joker(JOKER_TYPE_BLUEPRINT, 0),
            make_joker(JOKER_TYPE_BRAINSTORM, 0)
        };
        TEST_ASSERT_EQ_INT(joker_resolve_copy_index(mix, 3, 1), 0);
        TEST_ASSERT_EQ_INT(joker_resolve_copy_index(mix, 3, 2), 0);

        // Incompatible target: [BP, Egg] -> BP returns -1, Egg returns 1
        struct Joker incompat_row[2] = {
            make_joker(JOKER_TYPE_BLUEPRINT, 0),
            make_joker(JOKER_TYPE_EGG, 0)
        };
        TEST_ASSERT_EQ_INT(joker_resolve_copy_index(incompat_row, 2, 0), -1);
        TEST_ASSERT(!joker_is_copy_compatible(incompat_row, 2, 0));
        TEST_ASSERT_EQ_INT(joker_resolve_copy_index(incompat_row, 2, 1), 1);

        // Debuffed target or debuffed copier -> -1
        struct Joker deb_row[2] = {
            make_joker(JOKER_TYPE_BLUEPRINT, 0),
            make_joker(JOKER_TYPE_JOKER, 0)
        };
        deb_row[1].debuffed = true;
        TEST_ASSERT_EQ_INT(joker_resolve_copy_index(deb_row, 2, 0), -1);
        TEST_ASSERT_EQ_INT(joker_resolve_copy_index(deb_row, 2, 1), -1);
        deb_row[1].debuffed = false;
        deb_row[0].debuffed = true;
        TEST_ASSERT_EQ_INT(joker_resolve_copy_index(deb_row, 2, 0), -1);
        TEST_ASSERT_EQ_INT(joker_resolve_copy_index(deb_row, 2, 1), 1);
    }

    // ---------- 1. Astronomer ----------
    TEST_ASSERT_EQ_INT(joker_astronomer_planet_price(3, false), 3);
    TEST_ASSERT_EQ_INT(joker_astronomer_planet_price(3, true), 0);
    TEST_ASSERT_EQ_INT(joker_astronomer_booster_price(BOOSTER_PACK_TYPE_CELESTIAL, 6, true), 0);
    TEST_ASSERT_EQ_INT(joker_astronomer_booster_price(BOOSTER_PACK_TYPE_ARCANA, 6, true), 6);
    TEST_ASSERT_EQ_INT(joker_astronomer_booster_price(BOOSTER_PACK_TYPE_CELESTIAL, 6, false), 6);

    // ---------- 2. Baseball Card (incl. Blueprint copy & rarity check) ----------
    {
        struct Joker j[4] = {
            make_joker(JOKER_TYPE_CARD_SHARP, 0),    // Uncommon
            make_joker(JOKER_TYPE_JOKER, 0),         // Common
            make_joker(JOKER_TYPE_BLUEPRINT, 0),     // copies Baseball Card
            make_joker(JOKER_TYPE_BASEBALL_CARD, 0)  // Rare
        };
        TEST_ASSERT_EQ_INT(joker_baseball_card_triggers(j, 4, 0, JOKER_RARITY_UNCOMMON), 2);
        TEST_ASSERT_EQ_INT(joker_baseball_card_triggers(j, 4, 1, JOKER_RARITY_COMMON), 0);
        TEST_ASSERT_EQ_INT(joker_baseball_card_triggers(j, 4, 3, JOKER_RARITY_RARE), 0);
        j[3].debuffed = true; // debuffed Baseball Card -> neither it nor BP triggers
        TEST_ASSERT_EQ_INT(joker_baseball_card_triggers(j, 4, 0, JOKER_RARITY_UNCOMMON), 0);
    }

    // ---------- 3. Burnt Joker ----------
    TEST_ASSERT(joker_burnt_joker_triggers(0, false));
    TEST_ASSERT(!joker_burnt_joker_triggers(1, false));
    TEST_ASSERT(!joker_burnt_joker_triggers(0, true)); // The Hook doesn't trigger Burnt Joker

    // ---------- 4. Card Sharp ----------
    TEST_ASSERT(!joker_card_sharp_active(0));
    TEST_ASSERT(!joker_card_sharp_active(1));
    TEST_ASSERT(joker_card_sharp_active(2));
    TEST_ASSERT(joker_card_sharp_active(5));

    // ---------- 5. Cartomancer & Negative consumable slots ----------
    {
        struct Consumables c;
        memset(&c, 0, sizeof(c));
        c.item_count = 2;
        c.items[0].type = ITEM_TYPE_TAROT;
        c.items[0].tarot.edition = CARD_EDITION_BASE;
        c.items[1].type = ITEM_TYPE_PLANET;
        c.items[1].planet.edition = CARD_EDITION_BASE;
        TEST_ASSERT_EQ_INT(joker_consumable_occupied_slots(&c), 2);
        TEST_ASSERT(!joker_cartomancer_can_create(&c, 2));
        c.items[1].planet.edition = CARD_EDITION_NEGATIVE;
        TEST_ASSERT_EQ_INT(joker_consumable_occupied_slots(&c), 1);
        TEST_ASSERT(joker_cartomancer_can_create(&c, 2));
    }

    // ---------- 6. Certificate ----------
    {
        rng_set_seed("CERTSEED");
        memset(&g_joker_state, 0, sizeof(g_joker_state));
        TEST_ASSERT(joker_certificate_create_card(&g_joker_state));
        TEST_ASSERT_EQ_INT(g_joker_state.all_cards.card_count, 1);
        TEST_ASSERT_EQ_INT(g_joker_state.full_deck.card_count, 1);
        TEST_ASSERT_EQ_INT(g_joker_state.hand.card_count, 1);
        struct Card *created = g_joker_state.hand.cards[0];
        TEST_ASSERT(created == g_joker_state.full_deck.cards[0]);
        TEST_ASSERT(created->seal >= CARD_SEAL_GOLD && created->seal <= CARD_SEAL_PURPLE);
        TEST_ASSERT(created->rank < CARD_RANK_COUNT && created->suit < 4);
    }

    // ---------- 7. Chicot ----------
    TEST_ASSERT(joker_chicot_should_disable_boss(true, false));
    TEST_ASSERT(!joker_chicot_should_disable_boss(true, true));
    TEST_ASSERT(!joker_chicot_should_disable_boss(false, false));

    // ---------- 8. Diet Cola ----------
    {
        memset(&g_joker_state, 0, sizeof(g_joker_state));
        joker_diet_cola_on_sell(&g_joker_state);
        joker_diet_cola_on_sell(&g_joker_state);
        TEST_ASSERT_EQ_INT(g_joker_state.double_tags, 2);
    }

    // ---------- 9. Egg ----------
    {
        struct Joker egg = make_joker(JOKER_TYPE_EGG, 0);
        joker_egg_end_of_round(&egg);
        joker_egg_end_of_round(&egg);
        TEST_ASSERT_EQ_INT(egg.sell_bonus, 6);
    }

    // ---------- 10. Flash Card ----------
    {
        struct Joker fc = make_joker(JOKER_TYPE_FLASH_CARD, 0);
        joker_flash_card_on_reroll(&fc);
        joker_flash_card_on_reroll(&fc);
        joker_flash_card_on_reroll(&fc);
        TEST_ASSERT_EQ_INT(fc.param1, 6);
    }

    // ---------- 11. Gift Card ----------
    {
        struct Jokers js;
        struct Consumables cs;
        memset(&js, 0, sizeof(js));
        memset(&cs, 0, sizeof(cs));
        js.joker_count = 2;
        js.jokers[0] = make_joker(JOKER_TYPE_GIFT_CARD, 0);
        js.jokers[1] = make_joker(JOKER_TYPE_JOKER, 0);
        cs.item_count = 3;
        cs.items[0].type = ITEM_TYPE_TAROT;
        cs.items[1].type = ITEM_TYPE_PLANET;
        cs.items[2].type = ITEM_TYPE_SPECTRAL;

        joker_gift_card_end_of_round(&js, &cs);
        TEST_ASSERT_EQ_INT(js.jokers[0].sell_bonus, 1);
        TEST_ASSERT_EQ_INT(js.jokers[1].sell_bonus, 1);
        TEST_ASSERT_EQ_INT(cs.items[0].tarot.sell_bonus, 1);
        TEST_ASSERT_EQ_INT(cs.items[1].planet.sell_bonus, 1);
        TEST_ASSERT_EQ_INT(cs.items[2].spectral.sell_bonus, 1);
    }

    // ---------- 12. Hallucination ----------
    {
        struct Consumables c;
        memset(&c, 0, sizeof(c));
        TEST_ASSERT(joker_hallucination_can_create(&c, 2));
        c.item_count = 2;
        TEST_ASSERT(!joker_hallucination_can_create(&c, 2));
    }

    // ---------- 13. Luchador ----------
    TEST_ASSERT(joker_luchador_should_disable_boss(GAME_STAGE_INGAME, true, false));
    TEST_ASSERT(!joker_luchador_should_disable_boss(GAME_STAGE_SHOP, true, false));
    TEST_ASSERT(!joker_luchador_should_disable_boss(GAME_STAGE_INGAME, false, false));
    TEST_ASSERT(!joker_luchador_should_disable_boss(GAME_STAGE_INGAME, true, true));

    // ---------- 14. Matador ----------
    TEST_ASSERT_EQ_INT(joker_matador_dollars(true), 8);
    TEST_ASSERT_EQ_INT(joker_matador_dollars(false), 0);

    // ---------- 15. Mr. Bones ----------
    TEST_ASSERT(joker_mr_bones_saves(250.0, 1000.0));
    TEST_ASSERT(joker_mr_bones_saves(500.0, 1000.0));
    TEST_ASSERT(!joker_mr_bones_saves(249.0, 1000.0));
    TEST_ASSERT(!joker_mr_bones_saves(0.0, 0.0));

    // ---------- 16. Perkeo ----------
    {
        rng_set_seed("PERKEO1");
        struct Consumables c;
        memset(&c, 0, sizeof(c));
        TEST_ASSERT(!joker_perkeo_duplicate_consumable(&c)); // empty -> false

        c.item_count = 2;
        c.items[0].type = ITEM_TYPE_TAROT;
        c.items[0].tarot.type = TAROT_TYPE_DEATH;
        c.items[0].tarot.edition = CARD_EDITION_BASE;
        c.items[0].tarot.sell_bonus = 3;
        c.items[1].type = ITEM_TYPE_PLANET;
        c.items[1].planet.type = PLANET_TYPE_PLUTO;
        c.items[1].planet.edition = CARD_EDITION_BASE;

        TEST_ASSERT(joker_perkeo_duplicate_consumable(&c));
        TEST_ASSERT_EQ_INT(c.item_count, 3);
        // Copy must be Negative and NOT occupy a regular slot
        TEST_ASSERT_EQ_INT(joker_consumable_occupied_slots(&c), 2);
        if (c.items[2].type == ITEM_TYPE_TAROT)
        {
            TEST_ASSERT_EQ_INT(c.items[2].tarot.edition, CARD_EDITION_NEGATIVE);
            TEST_ASSERT_EQ_INT(c.items[2].tarot.sell_bonus, 0);
        }
        else
        {
            TEST_ASSERT_EQ_INT(c.items[2].planet.edition, CARD_EDITION_NEGATIVE);
            TEST_ASSERT_EQ_INT(c.items[2].planet.sell_bonus, 0);
        }
    }

    // ---------- 17. Ramen ----------
    {
        struct Joker ramen = make_joker(JOKER_TYPE_RAMEN, 200);
        TEST_ASSERT(!joker_ramen_on_discard(&ramen, 5));
        TEST_ASSERT_EQ_INT(ramen.param1, 195);
        TEST_ASSERT(!joker_ramen_on_discard(&ramen, 94));
        TEST_ASSERT_EQ_INT(ramen.param1, 101);
        TEST_ASSERT(joker_ramen_on_discard(&ramen, 1)); // hits 100 -> eaten!
        TEST_ASSERT_EQ_INT(ramen.param1, 100);
    }

    // ---------- 18. Reserved Parking ----------
    {
        struct Card c;
        memset(&c, 0, sizeof(c));
        c.rank = CARD_RANK_QUEEN;
        TEST_ASSERT(joker_reserved_parking_eligible(&c, false));
        c.debuffed = true;
        TEST_ASSERT(!joker_reserved_parking_eligible(&c, false));
        c.debuffed = false;
        c.rank = CARD_RANK_5;
        TEST_ASSERT(!joker_reserved_parking_eligible(&c, false));
        TEST_ASSERT(joker_reserved_parking_eligible(&c, true)); // Pareidolia
    }

    // ---------- 19. Showman ----------
    {
        struct Joker j[2] = { make_joker(JOKER_TYPE_JOKER, 0), make_joker(JOKER_TYPE_SHOWMAN, 0) };
        TEST_ASSERT(joker_showman_allows_duplicates(j, 2));
        j[1].debuffed = true;
        TEST_ASSERT(!joker_showman_allows_duplicates(j, 2));
    }

    // ---------- 20. Sixth Sense ----------
    {
        struct Card c6;
        memset(&c6, 0, sizeof(c6));
        c6.rank = CARD_RANK_6;
        struct Card *one[1] = { &c6 };
        struct Card *two[2] = { &c6, &c6 };
        TEST_ASSERT(joker_sixth_sense_triggers(0, one, 1));
        TEST_ASSERT(!joker_sixth_sense_triggers(1, one, 1)); // not first hand
        TEST_ASSERT(!joker_sixth_sense_triggers(0, two, 2)); // not single card
        c6.enhancement = CARD_ENHANCEMENT_STONE;
        TEST_ASSERT(!joker_sixth_sense_triggers(0, one, 1)); // Stone has no rank
        c6.enhancement = CARD_ENHANCEMENT_NONE;
        c6.debuffed = true;
        TEST_ASSERT(!joker_sixth_sense_triggers(0, one, 1)); // debuffed
        c6.debuffed = false;
        c6.rank = CARD_RANK_7;
        TEST_ASSERT(!joker_sixth_sense_triggers(0, one, 1)); // not a 6
    }

    // ---------- 21. Trading Card ----------
    TEST_ASSERT(joker_trading_card_triggers(0, 1, false));
    TEST_ASSERT(!joker_trading_card_triggers(1, 1, false)); // second discard
    TEST_ASSERT(!joker_trading_card_triggers(0, 2, false)); // > 1 card
    TEST_ASSERT(!joker_trading_card_triggers(0, 1, true));  // Hook discard

    // ---------- 22. Turtle Bean ----------
    {
        struct Joker tb = make_joker(JOKER_TYPE_TURTLE_BEAN, 5);
        TEST_ASSERT_EQ_INT(joker_turtle_bean_hand_size_bonus(&tb, 1), 5);
        tb.debuffed = true;
        TEST_ASSERT_EQ_INT(joker_turtle_bean_hand_size_bonus(&tb, 1), 0);
        tb.debuffed = false;

        for (int r = 4; r >= 1; r--)
        {
            TEST_ASSERT(!joker_turtle_bean_end_of_round(&tb));
            TEST_ASSERT_EQ_INT(tb.param1, r);
        }
        TEST_ASSERT(joker_turtle_bean_end_of_round(&tb)); // reaches 0 -> eaten
        TEST_ASSERT_EQ_INT(tb.param1, 0);
    }

    // ---------- 23. Shop pool gates (vanilla get_current_pool) ----------
    {
        static struct GameState pool_state;
        static struct Card deck[3];
        memset(&pool_state, 0, sizeof(pool_state));
        memset(deck, 0, sizeof(deck));
        for (int i = 0; i < 3; i++) pool_state.full_deck.cards[i] = &deck[i];
        pool_state.full_deck.card_count = 3;

        static const struct { int joker; int enhancement; } GATED[] = {
            { JOKER_TYPE_STEEL_JOKER,   CARD_ENHANCEMENT_STEEL },
            { JOKER_TYPE_STONE_JOKER,   CARD_ENHANCEMENT_STONE },
            { JOKER_TYPE_GLASS_JOKER,   CARD_ENHANCEMENT_GLASS },
            { JOKER_TYPE_GOLDEN_TICKET, CARD_ENHANCEMENT_GOLD },
            { JOKER_TYPE_LUCKY_CAT,     CARD_ENHANCEMENT_LUCKY },
        };
        const size_t gated_count = sizeof(GATED) / sizeof(GATED[0]);
        for (size_t g = 0; g < gated_count; g++)
        {
            TEST_CASE();
            TEST_ASSERT(!joker_in_shop_pool(&pool_state, GATED[g].joker, false));   // plain deck: closed
            deck[2].enhancement = (uint8_t)GATED[g].enhancement;
            TEST_ASSERT(joker_in_shop_pool(&pool_state, GATED[g].joker, false));    // one enhanced card opens it
            for (size_t o = 0; o < gated_count; o++)                                // ...and only that joker
            {
                if (o != g) TEST_ASSERT(!joker_in_shop_pool(&pool_state, GATED[o].joker, false));
            }
            deck[2].enhancement = CARD_ENHANCEMENT_NONE;
            TEST_ASSERT(!joker_in_shop_pool(&pool_state, GATED[g].joker, false));   // destroying it closes the gate again
        }

        // Gros Michel / Cavendish swap once a Gros Michel went extinct
        TEST_ASSERT(joker_in_shop_pool(&pool_state, JOKER_TYPE_GROS_MICHEL, false));
        TEST_ASSERT(!joker_in_shop_pool(&pool_state, JOKER_TYPE_CAVENDISH, false));
        TEST_ASSERT(!joker_in_shop_pool(&pool_state, JOKER_TYPE_GROS_MICHEL, true));
        TEST_ASSERT(joker_in_shop_pool(&pool_state, JOKER_TYPE_CAVENDISH, true));

        // every other joker is always in the pool
        int ungated = 0;
        for (int t = 0; t < JOKER_TYPE_COUNT; t++)
        {
            switch (t)
            {
                case JOKER_TYPE_STEEL_JOKER: case JOKER_TYPE_STONE_JOKER: case JOKER_TYPE_GLASS_JOKER:
                case JOKER_TYPE_GOLDEN_TICKET: case JOKER_TYPE_LUCKY_CAT: case JOKER_TYPE_GROS_MICHEL:
                case JOKER_TYPE_CAVENDISH:
                    continue;
                default:
                    TEST_ASSERT(joker_in_shop_pool(&pool_state, t, false) && joker_in_shop_pool(&pool_state, t, true));
                    ungated++;
            }
        }
        TEST_ASSERT_EQ_INT(ungated, JOKER_TYPE_COUNT - 7);
    }

    if (g_test_failures == 0) printf("test_jokers: OK\n");
    return g_test_failures;
}
