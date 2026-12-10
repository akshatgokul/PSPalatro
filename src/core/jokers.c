#include "jokers.h"
#include "rng.h"
#include "tags.h"

// core/jokers.c

// ---------- Blueprint / Brainstorm ----------

bool joker_is_blueprint_compatible(int joker_type)
{
    if (joker_type < 0 || joker_type >= JOKER_TYPE_COUNT) return false;

    // Exact 29 jokers with blueprint_compat = false in vanilla game.lua P_CENTERS
    switch (joker_type)
    {
        case JOKER_TYPE_FOUR_FINGERS:
        case JOKER_TYPE_CREDIT_CARD:
        case JOKER_TYPE_CHAOS_THE_CLOWN:
        case JOKER_TYPE_DELAYED_GRAT:
        case JOKER_TYPE_PAREIDOLIA:
        case JOKER_TYPE_EGG:
        case JOKER_TYPE_SPLASH:
        case JOKER_TYPE_SIXTH_SENSE:
        case JOKER_TYPE_SHORTCUT:
        case JOKER_TYPE_CLOUD_9:
        case JOKER_TYPE_ROCKET:
        case JOKER_TYPE_MIDAS_MASK:
        case JOKER_TYPE_GIFT_CARD:
        case JOKER_TYPE_TURTLE_BEAN:
        case JOKER_TYPE_TO_THE_MOON:
        case JOKER_TYPE_JUGGLER:
        case JOKER_TYPE_DRUNKARD:
        case JOKER_TYPE_GOLDEN_JOKER:
        case JOKER_TYPE_TRADING_CARD:
        case JOKER_TYPE_MR_BONES:
        case JOKER_TYPE_TROUBADOUR:
        case JOKER_TYPE_SMEARED_JOKER:
        case JOKER_TYPE_SHOWMAN:
        case JOKER_TYPE_MERRY_ANDY:
        case JOKER_TYPE_OOPS_ALL_6S:
        case JOKER_TYPE_INVISIBLE_JOKER:
        case JOKER_TYPE_SATELLITE:
        case JOKER_TYPE_ASTRONOMER:
        case JOKER_TYPE_CHICOT:
            return false;
        default:
            return true;
    }
}

int joker_resolve_copy_index(const struct Joker jokers[], int count, int index)
{
    if (jokers == NULL || count <= 0 || index < 0 || index >= count) return -1;
    if (jokers[index].debuffed) return -1;

    int cur = index;
    bool copied = false;
    int steps = 0;

    while (jokers[cur].type == JOKER_TYPE_BLUEPRINT || jokers[cur].type == JOKER_TYPE_BRAINSTORM)
    {
        if (jokers[cur].debuffed) return -1;

        int next = -1;
        if (jokers[cur].type == JOKER_TYPE_BLUEPRINT)
        {
            next = cur + 1;
            if (next >= count) return -1;
        }
        else // JOKER_TYPE_BRAINSTORM
        {
            if (cur == 0) return -1;
            next = 0;
        }

        copied = true;
        steps++;
        // Cycle guard: a valid acyclic chain over `count` jokers has at most
        // `count - 1` hops (vanilla caps at #G.jokers.cards + 1).
        if (steps >= count) return -1;

        cur = next;
        if (cur == index) return -1;
    }

    if (jokers[cur].debuffed) return -1;
    if (copied && !joker_is_blueprint_compatible(jokers[cur].type)) return -1;

    return cur;
}

bool joker_is_copy_compatible(const struct Joker jokers[], int count, int index)
{
    if (jokers == NULL || count <= 0 || index < 0 || index >= count) return false;
    if (jokers[index].type != JOKER_TYPE_BLUEPRINT && jokers[index].type != JOKER_TYPE_BRAINSTORM) return false;

    return joker_resolve_copy_index(jokers, count, index) >= 0;
}

// ---------- Shop pool gates ----------

int joker_count_enhanced(const struct CardReferences *deck, int enhancement)
{
    int n = 0;
    for (int i = 0; i < deck->card_count; i++)
    {
        if (deck->cards[i]->enhancement == enhancement) n++;
    }
    return n;
}

bool joker_in_shop_pool(const struct GameState *state, int joker_type, bool gros_michel_extinct)
{
    int gate;
    switch (joker_type)
    {
        case JOKER_TYPE_GROS_MICHEL: return !gros_michel_extinct;
        case JOKER_TYPE_CAVENDISH:   return gros_michel_extinct;
        case JOKER_TYPE_STEEL_JOKER:   gate = CARD_ENHANCEMENT_STEEL; break;
        case JOKER_TYPE_STONE_JOKER:   gate = CARD_ENHANCEMENT_STONE; break;
        case JOKER_TYPE_GLASS_JOKER:   gate = CARD_ENHANCEMENT_GLASS; break;
        case JOKER_TYPE_GOLDEN_TICKET: gate = CARD_ENHANCEMENT_GOLD; break;
        case JOKER_TYPE_LUCKY_CAT:     gate = CARD_ENHANCEMENT_LUCKY; break;
        default: return true;
    }

    return joker_count_enhanced(&state->full_deck, gate) > 0;
}

// ---------- Suit / face / scoring predicates ----------

bool joker_card_is_suit(const struct Card *card, int suit, bool smeared)
{
    if (card->enhancement == CARD_ENHANCEMENT_STONE) return false;
    if (card->enhancement == CARD_ENHANCEMENT_WILD) return true;
    // suit ids alternate red/black: Hearts 0, Clubs 1, Diamonds 2, Spades 3
    if (smeared) return (card->suit & 1) == (suit & 1);
    return card->suit == suit;
}

bool joker_card_is_face(const struct Card *card, bool pareidolia)
{
    if (pareidolia) return true;
    if (card->enhancement == CARD_ENHANCEMENT_STONE) return false;
    return card->rank == CARD_RANK_JACK || card->rank == CARD_RANK_QUEEN || card->rank == CARD_RANK_KING;
}

bool joker_blackboard_active(struct Card *const held[], int held_count, bool smeared)
{
    for (int i = 0; i < held_count; i++)
    {
        if (!joker_card_is_suit(held[i], CARD_SUIT_CLUBS, smeared) &&
            !joker_card_is_suit(held[i], CARD_SUIT_SPADES, smeared)) return false;
    }
    return true;
}

// Vanilla fills each suit at most once: non-Wild cards first (first matching
// suit in `order` that is still empty), then Wild cards the same way.
static void fill_suits_once(struct Card *const cards[], int count, bool smeared, const int order[4], bool wild_pass, int suits[4])
{
    for (int i = 0; i < count; i++)
    {
        if (cards[i]->debuffed) continue;
        if ((cards[i]->enhancement == CARD_ENHANCEMENT_WILD) != wild_pass) continue;
        for (int k = 0; k < 4; k++)
        {
            if (joker_card_is_suit(cards[i], order[k], smeared) && suits[order[k]] == 0)
            {
                suits[order[k]]++;
                break;
            }
        }
    }
}

bool joker_flower_pot_active(struct Card *const scoring[], int scoring_count, bool smeared)
{
    static const int order[4] = { CARD_SUIT_HEARTS, CARD_SUIT_DIAMONDS, CARD_SUIT_SPADES, CARD_SUIT_CLUBS };
    int suits[4] = { 0, 0, 0, 0 };
    fill_suits_once(scoring, scoring_count, smeared, order, false, suits);
    fill_suits_once(scoring, scoring_count, smeared, order, true, suits);
    return suits[0] > 0 && suits[1] > 0 && suits[2] > 0 && suits[3] > 0;
}

bool joker_seeing_double_active(struct Card *const scoring[], int scoring_count, bool smeared)
{
    static const int wild_order[4] = { CARD_SUIT_CLUBS, CARD_SUIT_DIAMONDS, CARD_SUIT_SPADES, CARD_SUIT_HEARTS };
    int suits[4] = { 0, 0, 0, 0 };

    // non-Wild cards count every suit they match
    for (int i = 0; i < scoring_count; i++)
    {
        if (scoring[i]->debuffed) continue;
        if (scoring[i]->enhancement == CARD_ENHANCEMENT_WILD) continue;
        for (int s = 0; s < 4; s++)
        {
            if (joker_card_is_suit(scoring[i], s, smeared)) suits[s]++;
        }
    }
    // Wild cards fill Clubs first, then any other still-empty suit
    fill_suits_once(scoring, scoring_count, smeared, wild_order, true, suits);

    return suits[CARD_SUIT_CLUBS] > 0 &&
           (suits[CARD_SUIT_HEARTS] > 0 || suits[CARD_SUIT_DIAMONDS] > 0 || suits[CARD_SUIT_SPADES] > 0);
}

int joker_bootstraps_mult(int dollars)
{
    // math.floor(dollars / 5) >= 1; nothing at or below $4 (including debt)
    return dollars >= 5 ? 2 * (dollars / 5) : 0;
}

// ---------- Remaining 22 enabled jokers ----------

int joker_astronomer_planet_price(int base_price, bool has_astronomer)
{
    return has_astronomer ? 0 : base_price;
}

int joker_astronomer_booster_price(int booster_type, int base_price, bool has_astronomer)
{
    if (has_astronomer && booster_type == BOOSTER_PACK_TYPE_CELESTIAL) return 0;
    return base_price;
}

int joker_baseball_card_triggers(const struct Joker jokers[], int count, int target_index, int target_rarity)
{
    if (target_rarity != JOKER_RARITY_UNCOMMON) return 0;

    int triggers = 0;
    for (int i = 0; i < count; i++)
    {
        if (i == target_index) continue;
        int resolved = joker_resolve_copy_index(jokers, count, i);
        if (resolved >= 0 && jokers[resolved].type == JOKER_TYPE_BASEBALL_CARD && resolved != target_index)
        {
            triggers++;
        }
    }
    return triggers;
}

bool joker_burnt_joker_triggers(int discards_used_before, bool is_hook_discard)
{
    return !is_hook_discard && discards_used_before <= 0;
}

bool joker_card_sharp_active(int played_this_round)
{
    // Vanilla: G.GAME.hands[scoring_name].played_this_round > 1
    return played_this_round > 1;
}

int joker_consumable_occupied_slots(const struct Consumables *consumables)
{
    int occupied = 0;
    for (int i = 0; i < consumables->item_count; i++)
    {
        int edition = CARD_EDITION_BASE;
        switch (consumables->items[i].type)
        {
            case ITEM_TYPE_PLANET:   edition = consumables->items[i].planet.edition;   break;
            case ITEM_TYPE_TAROT:    edition = consumables->items[i].tarot.edition;    break;
            case ITEM_TYPE_SPECTRAL: edition = consumables->items[i].spectral.edition; break;
            default: break;
        }
        if (edition != CARD_EDITION_NEGATIVE) occupied++;
    }
    return occupied;
}

bool joker_cartomancer_can_create(const struct Consumables *consumables, int consumable_slots)
{
    return consumables->item_count < MAX_CONSUMABLES &&
           joker_consumable_occupied_slots(consumables) < consumable_slots;
}

int joker_certificate_pick_seal(void)
{
    // Vanilla card.lua:2397: equal 25% split across Red, Blue, Gold, Purple
    static const int seals[4] = {
        CARD_SEAL_RED, CARD_SEAL_BLUE, CARD_SEAL_GOLD, CARD_SEAL_PURPLE
    };
    return seals[rng_range(RNG_STREAM_OTHER, 0, 3)];
}

bool joker_certificate_create_card(struct GameState *state)
{
    if (state->all_cards.card_count >= MAX_CARDS) return false;
    if (state->full_deck.card_count >= MAX_CARDS) return false;
    if (state->hand.card_count >= MAX_CARDS) return false;

    struct Card *card = &state->all_cards.cards[state->all_cards.card_count++];
    memset(card, 0, sizeof(*card));
    card->rank = (uint8_t)rng_range(RNG_STREAM_OTHER, 0, CARD_RANK_COUNT - 1);
    card->suit = (uint8_t)rng_range(RNG_STREAM_OTHER, 0, 3);
    card->enhancement = CARD_ENHANCEMENT_NONE;
    card->edition = CARD_EDITION_BASE;
    card->seal = (uint8_t)joker_certificate_pick_seal();
    card->draw.alpha = 1.0f;
    card->draw.scale = 1.0f;

    state->full_deck.cards[state->full_deck.card_count++] = card;
    state->hand.cards[state->hand.card_count++] = card;
    return true;
}

bool joker_chicot_should_disable_boss(bool is_boss, bool already_disabled)
{
    return is_boss && !already_disabled;
}

void joker_diet_cola_on_sell(struct GameState *state)
{
    tag_add(state, TAG_DOUBLE, GAME_POKER_HAND_NONE);
}

void joker_egg_end_of_round(struct Joker *egg)
{
    egg->sell_bonus += 3;
}

void joker_flash_card_on_reroll(struct Joker *joker)
{
    joker->param1 += 2;
}

void joker_gift_card_end_of_round(struct Jokers *jokers, struct Consumables *consumables)
{
    for (int i = 0; i < jokers->joker_count; i++)
    {
        jokers->jokers[i].sell_bonus += 1;
    }
    for (int i = 0; i < consumables->item_count; i++)
    {
        switch (consumables->items[i].type)
        {
            case ITEM_TYPE_PLANET:   consumables->items[i].planet.sell_bonus += 1;   break;
            case ITEM_TYPE_TAROT:    consumables->items[i].tarot.sell_bonus += 1;    break;
            case ITEM_TYPE_SPECTRAL: consumables->items[i].spectral.sell_bonus += 1; break;
            default: break;
        }
    }
}

bool joker_hallucination_can_create(const struct Consumables *consumables, int consumable_slots)
{
    return consumables->item_count < MAX_CONSUMABLES &&
           joker_consumable_occupied_slots(consumables) < consumable_slots;
}

bool joker_luchador_should_disable_boss(int stage, bool is_boss, bool already_disabled)
{
    return stage == GAME_STAGE_INGAME && is_boss && !already_disabled;
}

int joker_matador_dollars(bool blind_triggered)
{
    return blind_triggered ? 8 : 0;
}

bool joker_mr_bones_saves(double score, double blind_score)
{
    if (blind_score <= 0.0) return false;
    // Vanilla: G.GAME.chips / G.GAME.blind.chips >= 0.25
    return (score / blind_score) >= 0.25;
}

bool joker_perkeo_duplicate_consumable(struct Consumables *consumables)
{
    if (consumables->item_count <= 0 || consumables->item_count >= MAX_CONSUMABLES) return false;

    int src_idx = rng_range(RNG_STREAM_OTHER, 0, consumables->item_count - 1);
    struct ConsumableItem copy = consumables->items[src_idx];
    switch (copy.type)
    {
        case ITEM_TYPE_PLANET:
            copy.planet.edition = CARD_EDITION_NEGATIVE;
            copy.planet.sell_bonus = 0;
            break;
        case ITEM_TYPE_TAROT:
            copy.tarot.edition = CARD_EDITION_NEGATIVE;
            copy.tarot.sell_bonus = 0;
            break;
        case ITEM_TYPE_SPECTRAL:
            copy.spectral.edition = CARD_EDITION_NEGATIVE;
            copy.spectral.sell_bonus = 0;
            break;
        default:
            return false;
    }

    consumables->items[consumables->item_count++] = copy;
    return true;
}

bool joker_ramen_on_discard(struct Joker *joker, int cards_discarded)
{
    if (cards_discarded <= 0) return false;
    // param1 stores X-mult x100 (starts at 200 = X2.00; -1 per discarded card)
    joker->param1 -= cards_discarded;
    if (joker->param1 <= 100)
    {
        joker->param1 = 100;
        return true; // eaten
    }
    return false;
}

bool joker_reserved_parking_eligible(const struct Card *card, bool pareidolia)
{
    if (card->debuffed) return false;
    return joker_card_is_face(card, pareidolia);
}

bool joker_showman_allows_duplicates(const struct Joker jokers[], int count)
{
    for (int i = 0; i < count; i++)
    {
        if (!jokers[i].debuffed && jokers[i].type == JOKER_TYPE_SHOWMAN) return true;
    }
    return false;
}

bool joker_sixth_sense_triggers(int hands_played_in_round, struct Card *const played[], int played_count)
{
    if (hands_played_in_round != 0 || played_count != 1) return false;
    const struct Card *card = played[0];
    if (card->debuffed || card->enhancement == CARD_ENHANCEMENT_STONE) return false;
    return card->rank == CARD_RANK_6;
}

bool joker_trading_card_triggers(int discards_used_before, int discarded_count, bool is_hook_discard)
{
    return !is_hook_discard && discards_used_before <= 0 && discarded_count == 1;
}

int joker_turtle_bean_hand_size_bonus(const struct Joker jokers[], int count)
{
    int bonus = 0;
    for (int i = 0; i < count; i++)
    {
        if (!jokers[i].debuffed && jokers[i].type == JOKER_TYPE_TURTLE_BEAN && jokers[i].param1 > 0)
        {
            bonus += jokers[i].param1;
        }
    }
    return bonus;
}

bool joker_turtle_bean_end_of_round(struct Joker *joker)
{
    joker->param1 -= 1;
    if (joker->param1 <= 0)
    {
        joker->param1 = 0;
        return true; // eaten
    }
    return false;
}

// ---------- Scaling jokers (vanilla card.lua calculate_joker, 1.0.0n values) ----------

#define LOYALTY_EVERY       5
#define YORICK_DISCARDS     23

bool joker_on_hand_before(struct Joker *joker, struct Card *const played[], int played_count,
                          bool has_straight, const int hands_played[], int hand)
{
    if (joker->debuffed) return false;
    switch (joker->type)
    {
        case JOKER_TYPE_VAMPIRE:
        {
            // balatro_src/game.lua:438 config = {extra = 0.2, Xmult = 1}
            int stripped = 0;
            for (int i = 0; i < played_count; i++)
            {
                if (played[i]->enhancement != CARD_ENHANCEMENT_NONE && !played[i]->debuffed)
                {
                    played[i]->enhancement = CARD_ENHANCEMENT_NONE;
                    stripped++;
                }
            }
            joker->param1 += 10 * stripped;
            return stripped > 0;
        }
        case JOKER_TYPE_OBELISK:
        {
            for (int h = GAME_POKER_HAND_NONE + 1; h < GAME_POKER_HAND_COUNT; h++)
            {
                if (h != hand && hands_played[h] >= hands_played[hand])
                {
                    joker->param1 += 20;
                    return true;
                }
            }
            // this hand is the strictly most played one
            bool was_charged = joker->param1 > 100;
            joker->param1 = 100;
            return was_charged;
        }
        case JOKER_TYPE_RUNNER:
            if (!has_straight) return false;
            joker->param1 += 15;
            return true;
        case JOKER_TYPE_SQUARE_JOKER:
            if (played_count != 4) return false;
            joker->param1 += 4;
            return true;
        default:
            return false;
    }
}

void joker_loyalty_on_hand_played(struct Joker *joker)
{
    // counts absolute hands, so it keeps ticking while debuffed
    if (joker->type != JOKER_TYPE_LOYALTY_CARD) return;
    joker->param1 = joker->param1 > 0 ? joker->param1 - 1 : LOYALTY_EVERY;
}

bool joker_loyalty_active(int remaining)
{
    return remaining == LOYALTY_EVERY;
}

bool joker_on_card_scored(struct Joker *joker, const struct Card *card)
{
    if (joker->debuffed || joker->type != JOKER_TYPE_WEE_JOKER) return false;
    if (card->enhancement == CARD_ENHANCEMENT_STONE || card->rank != CARD_RANK_2) return false;
    joker->param1 += 8;
    return true;
}

bool joker_on_card_discarded(struct Joker *joker, const struct Card *card, bool smeared)
{
    if (joker->debuffed) return false;
    switch (joker->type)
    {
        case JOKER_TYPE_CASTLE:
            if (card->debuffed || !joker_card_is_suit(card, joker->param2, smeared)) return false;
            joker->param1 += 3;
            return true;
        case JOKER_TYPE_HIT_THE_ROAD:
            if (card->debuffed || card->enhancement == CARD_ENHANCEMENT_STONE || card->rank != CARD_RANK_JACK) return false;
            joker->param1 += 50;
            return true;
        case JOKER_TYPE_YORICK:
            // 1.0.1f: starts at X1, gains X1 every 23 cards discarded
            if (--joker->param2 > 0) return false;
            joker->param2 = 23;
            joker->param1 += 100;
            return true;
        default:
            return false;
    }
}

bool joker_on_planet_used(struct Joker *joker)
{
    if (joker->debuffed || joker->type != JOKER_TYPE_CONSTELLATION) return false;
    joker->param1 += 10;
    return true;
}

bool joker_on_card_sold(struct Joker *joker)
{
    // balatro_src/game.lua:477 config = {extra = 0.5}
    if (joker->debuffed || joker->type != JOKER_TYPE_CAMPFIRE) return false;
    joker->param1 += 25;
    return true;
}

bool joker_on_playing_cards_added(struct Joker *joker, int count)
{
    if (joker->debuffed || joker->type != JOKER_TYPE_HOLOGRAM || count <= 0) return false;
    joker->param1 += 25 * count;
    return true;
}

bool joker_on_cards_destroyed(struct Joker *joker, int faces, int glass)
{
    if (joker->debuffed) return false;
    if (joker->type == JOKER_TYPE_CANIO && faces > 0)
    {
        joker->param1 += 100 * faces;
        return true;
    }
    if (joker->type == JOKER_TYPE_GLASS_JOKER && glass > 0)
    {
        // balatro_src/game.lua:493 config = {extra = 0.5, Xmult = 1}
        joker->param1 += 75 * glass;
        return true;
    }
    return false;
}

bool joker_on_round_won(struct Joker *joker, bool boss_defeated)
{
    if (joker->debuffed) return false;
    if ((joker->type == JOKER_TYPE_CAMPFIRE && boss_defeated) || joker->type == JOKER_TYPE_HIT_THE_ROAD)
    {
        bool was_charged = joker->param1 > 100;
        joker->param1 = 100;
        return was_charged;
    }
    return false;
}

int joker_erosion_mult(int starting_deck_size, int deck_count)
{
    return starting_deck_size > deck_count ? 4 * (starting_deck_size - deck_count) : 0;
}

int joker_castle_pick_suit(const struct CardReferences *deck)
{
    int eligible = 0;
    for (int i = 0; i < deck->card_count; i++)
    {
        if (deck->cards[i]->enhancement != CARD_ENHANCEMENT_STONE) eligible++;
    }
    if (eligible == 0) return CARD_SUIT_SPADES;

    int pick = rng_range(RNG_STREAM_OTHER, 0, eligible - 1);
    for (int i = 0; i < deck->card_count; i++)
    {
        if (deck->cards[i]->enhancement == CARD_ENHANCEMENT_STONE) continue;
        if (pick-- == 0) return deck->cards[i]->suit;
    }
    return CARD_SUIT_SPADES;
}

// ---------- Invisible Joker, Fortune Teller, Mail-In Rebate (balatro_src 1.0.0n) ----------

bool joker_invisible_end_of_round(struct Joker *joker)
{
    // balatro_src/card.lua:2862-2872
    if (joker->debuffed || joker->type != JOKER_TYPE_INVISIBLE_JOKER) return false;
    joker->param1 += 1;
    return joker->param1 >= INVISIBLE_JOKER_ROUNDS;
}

bool joker_invisible_on_sell(struct Jokers *jokers, int self_index, int max_slots)
{
    // balatro_src/card.lua:2299-2322
    if (self_index < 0 || self_index >= jokers->joker_count) return false;
    const struct Joker *self = &jokers->jokers[self_index];
    if (self->debuffed || self->type != JOKER_TYPE_INVISIBLE_JOKER) return false;
    if (self->param1 < INVISIBLE_JOKER_ROUNDS) return false;
    if (jokers->joker_count <= 1) return false;
    // Lua checks `#G.jokers.cards <= G.jokers.config.card_limit` before self is removed
    if (jokers->joker_count > max_slots || jokers->joker_count >= MAX_JOKERS) return false;

    int other_count = jokers->joker_count - 1;
    int pick = rng_range(RNG_STREAM_OTHER, 0, other_count - 1);
    int src_idx = (pick >= self_index) ? pick + 1 : pick;

    struct Joker copy = jokers->jokers[src_idx];
    // card.lua:2312: strip Negative edition when copying
    if (copy.edition == CARD_EDITION_NEGATIVE) copy.edition = CARD_EDITION_BASE;
    // card.lua:2313: reset invis_rounds if copying another Invisible Joker
    if (copy.type == JOKER_TYPE_INVISIBLE_JOKER) copy.param1 = 0;

    jokers->jokers[jokers->joker_count++] = copy;
    return true;
}

int joker_fortune_teller_mult(int tarots_used)
{
    // balatro_src/game.lua:457, card.lua:3947-3954
    return tarots_used > 0 ? tarots_used : 0;
}

int joker_mail_in_rebate_dollars(const struct Card *card, int target_rank)
{
    // balatro_src/game.lua:454 config = {extra = 3}, card.lua:2738-2747
    if (card == NULL || card->debuffed || card->enhancement == CARD_ENHANCEMENT_STONE) return 0;
    return card->rank == target_rank ? 5 : 0;
}

int joker_mail_in_rebate_pick_rank(const struct CardReferences *deck)
{
    int eligible = 0;
    for (int i = 0; i < deck->card_count; i++)
    {
        if (deck->cards[i]->enhancement != CARD_ENHANCEMENT_STONE) eligible++;
    }
    if (eligible == 0) return CARD_RANK_ACE;

    int pick = rng_range(RNG_STREAM_OTHER, 0, eligible - 1);
    for (int i = 0; i < deck->card_count; i++)
    {
        if (deck->cards[i]->enhancement == CARD_ENHANCEMENT_STONE) continue;
        if (pick-- == 0) return deck->cards[i]->rank;
    }
    return CARD_RANK_ACE;
}
