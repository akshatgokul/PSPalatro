#include "blinds.h"
#include "jokers.h"
#include "rng.h"
#include "decks.h"

// core/blinds.c — vanilla blind.lua implementation for all 28 boss blinds.

int blind_current_type(const struct GameState *state)
{
    if (state->blind < 0 || state->blind >= 3) return GAME_BLIND_SMALL;
    return state->current_blinds[state->blind].type;
}

bool blind_current_is_boss(const struct GameState *state)
{
    if (state->blind < 0 || state->blind >= 3) return false;
    return state->current_blinds[state->blind].boss;
}

static bool is_eligible_boss(const struct BlindType *t, int ante)
{
    if (ante % 8 == 0)
    {
        return t->showdown && !challenge_is_banned(challenge_active(), CH_BAN_BLIND, t->type);
    }
    return t->boss && !t->showdown && ante >= t->min && !challenge_is_banned(challenge_active(), CH_BAN_BLIND, t->type);
}

int blind_pick_boss(bool boss_used[GAME_BLIND_TYPE_COUNT],
                    int ante,
                    const struct BlindType types[GAME_BLIND_TYPE_COUNT])
{
    int pool[GAME_BLIND_TYPE_COUNT];
    int count = 0;

    for (int i = 0; i < GAME_BLIND_TYPE_COUNT; i++)
    {
        if (is_eligible_boss(&types[i], ante) && !boss_used[i])
        {
            pool[count++] = i;
        }
    }

    // All eligible bosses have been used this cycle: reset them and repopulate
    if (count == 0)
    {
        for (int i = 0; i < GAME_BLIND_TYPE_COUNT; i++)
        {
            if (is_eligible_boss(&types[i], ante))
            {
                boss_used[i] = false;
                pool[count++] = i;
            }
        }
    }

    if (count == 0) return GAME_BLIND_LARGE;

    int chosen = pool[rng_range(RNG_STREAM_BLIND, 0, count - 1)];
    boss_used[chosen] = true;
    return chosen;
}

void blind_debuff_card(const struct GameState *state,
                       struct Card *card,
                       bool smeared,
                       bool pareidolia)
{
    if (state->blind_state.disabled || !blind_current_is_boss(state))
    {
        card->debuffed = card->perma_debuff;
        return;
    }

    switch (blind_current_type(state))
    {
        case GAME_BLIND_CLUB:
            card->debuffed = joker_card_is_suit(card, CARD_SUIT_CLUBS, smeared);
            break;
        case GAME_BLIND_GOAD:
            card->debuffed = joker_card_is_suit(card, CARD_SUIT_SPADES, smeared);
            break;
        case GAME_BLIND_WINDOW:
            card->debuffed = joker_card_is_suit(card, CARD_SUIT_DIAMONDS, smeared);
            break;
        case GAME_BLIND_HEAD:
            card->debuffed = joker_card_is_suit(card, CARD_SUIT_HEARTS, smeared);
            break;
        case GAME_BLIND_PLANT:
            card->debuffed = joker_card_is_face(card, pareidolia);
            break;
        case GAME_BLIND_PILLAR:
            card->debuffed = card->played_this_ante;
            break;
        case GAME_BLIND_VERDANT_LEAF:
            card->debuffed = true;
            break;
        default:
            card->debuffed = false;
            break;
    }
    if (card->perma_debuff) card->debuffed = true;
}

void blind_refresh_all_debuffs(struct GameState *state,
                               bool smeared,
                               bool pareidolia)
{
    for (int i = 0; i < state->all_cards.card_count; i++)
    {
        blind_debuff_card(state, &state->all_cards.cards[i], smeared, pareidolia);
    }
}

void blind_on_start(struct GameState *state, bool smeared, bool pareidolia)
{
    state->blind_state.disabled = false;
    state->blind_state.triggered = false;
    state->blind_state.prepped = false;
    state->blind_state.eye_hands_played_mask = 0;
    state->blind_state.mouth_only_hand = GAME_POKER_HAND_NONE;
    state->blind_state.discards_sub = 0;
    state->blind_state.hands_sub = 0;
    state->blind_state.manacle_active = false;
    state->blind_state.chip_target_mult = 1.0;

    state->blind_state.ox_most_played_hand =
        (state->stats.most_played_poker_hand > GAME_POKER_HAND_NONE &&
         state->stats.most_played_poker_hand < GAME_POKER_HAND_COUNT)
        ? state->stats.most_played_poker_hand
        : GAME_POKER_HAND_HIGH_CARD;

    for (int i = 0; i < state->all_cards.card_count; i++)
    {
        state->all_cards.cards[i].face_down = false;
        state->all_cards.cards[i].forced_selection = false;
        state->all_cards.cards[i].debuffed = state->all_cards.cards[i].perma_debuff;
    }
    for (int i = 0; i < state->jokers.joker_count; i++)
    {
        struct Joker *j = &state->jokers.jokers[i];
        j->debuffed = (j->perishable && j->perish_tally <= 0);
        j->face_down = false;
    }

    if (blind_current_is_boss(state))
    {
        switch (blind_current_type(state))
        {
            case GAME_BLIND_WATER:
                state->blind_state.discards_sub = state->current_discards;
                state->current_discards = 0;
                break;
            case GAME_BLIND_NEEDLE:
                if (state->current_hands > 1)
                {
                    state->blind_state.hands_sub = state->current_hands - 1;
                    state->current_hands = 1;
                }
                break;
            case GAME_BLIND_MANACLE:
                state->blind_state.manacle_active = true;
                break;
            case GAME_BLIND_AMBER_ACORN:
                if (state->jokers.joker_count > 0)
                {
                    for (int i = 0; i < state->jokers.joker_count; i++)
                    {
                        state->jokers.jokers[i].face_down = true;
                    }
                    // Shuffle jokers (Fisher-Yates using RNG_STREAM_BLIND)
                    for (int i = state->jokers.joker_count - 1; i > 0; i--)
                    {
                        int j = rng_range(RNG_STREAM_BLIND, 0, i);
                        if (j != i)
                        {
                            struct Joker tmp = state->jokers.jokers[i];
                            state->jokers.jokers[i] = state->jokers.jokers[j];
                            state->jokers.jokers[j] = tmp;
                        }
                    }
                }
                break;
            case GAME_BLIND_CRIMSON_HEART:
                state->blind_state.prepped = true;
                break;
            default:
                break;
        }
    }

    blind_refresh_all_debuffs(state, smeared, pareidolia);
}

bool blind_disable(struct GameState *state, bool smeared, bool pareidolia)
{
    if (state->blind_state.disabled || !blind_current_is_boss(state)) return false;

    state->blind_state.disabled = true;

    for (int i = 0; i < state->jokers.joker_count; i++)
    {
        struct Joker *j = &state->jokers.jokers[i];
        j->face_down = false;
        j->debuffed = (j->perishable && j->perish_tally <= 0);
    }

    for (int i = 0; i < state->all_cards.card_count; i++)
    {
        state->all_cards.cards[i].face_down = false;
        state->all_cards.cards[i].forced_selection = false;
    }

    switch (blind_current_type(state))
    {
        case GAME_BLIND_WATER:
            state->current_discards += state->blind_state.discards_sub;
            state->blind_state.discards_sub = 0;
            break;
        case GAME_BLIND_NEEDLE:
            state->current_hands += state->blind_state.hands_sub;
            state->blind_state.hands_sub = 0;
            break;
        case GAME_BLIND_MANACLE:
            state->blind_state.manacle_active = false;
            break;
        case GAME_BLIND_WALL:
            // Vanilla blind.lua:378: self.chips = self.chips / 2
            state->blind_state.chip_target_mult = 0.5;
            break;
        case GAME_BLIND_VIOLET_VESSEL:
            // Vanilla blind.lua:394: self.chips = self.chips / 3
            state->blind_state.chip_target_mult = 1.0 / 3.0;
            break;
        default:
            break;
    }

    blind_refresh_all_debuffs(state, smeared, pareidolia);
    return true;
}

void blind_on_defeat(struct GameState *state)
{
    for (int i = 0; i < state->jokers.joker_count; i++)
    {
        struct Joker *j = &state->jokers.jokers[i];
        j->face_down = false;
        j->debuffed = (j->perishable && j->perish_tally <= 0);
    }
    for (int i = 0; i < state->all_cards.card_count; i++)
    {
        state->all_cards.cards[i].face_down = false;
        state->all_cards.cards[i].debuffed = state->all_cards.cards[i].perma_debuff;
        state->all_cards.cards[i].forced_selection = false;
    }
    state->blind_state.manacle_active = false;
    state->blind_state.prepped = false;
    state->blind_state.chip_target_mult = 1.0;
}

void blind_on_new_ante(struct GameState *state)
{
    for (int i = 0; i < state->all_cards.card_count; i++)
    {
        state->all_cards.cards[i].played_this_ante = false;
    }
}

bool blind_stay_flipped(const struct GameState *state,
                        const struct Card *card,
                        bool pareidolia,
                        int oops_count)
{
    if (state->blind_state.disabled || !blind_current_is_boss(state)) return false;

    switch (blind_current_type(state))
    {
        case GAME_BLIND_HOUSE:
            return state->hands_played_in_round == 0 && state->discards_used_in_round == 0;
        case GAME_BLIND_MARK:
            return joker_card_is_face(card, pareidolia);
        case GAME_BLIND_FISH:
            return state->blind_state.prepped;
        case GAME_BLIND_WHEEL:
        {
            int num = 1;
            for (int i = 0; i < oops_count && num < 7; i++) num *= 2;
            if (num >= 7) return true;
            return rng_chance(RNG_STREAM_EVENT, num, 7);
        }
        default:
            return false;
    }
}

void blind_on_drawn_to_hand(struct GameState *state)
{
    if (!state->blind_state.disabled && blind_current_is_boss(state))
    {
        int type = blind_current_type(state);

        if (type == GAME_BLIND_CERULEAN_BELL && state->hand.card_count > 0)
        {
            bool any_forced = false;
            for (int i = 0; i < state->hand.card_count; i++)
            {
                if (state->hand.cards[i]->forced_selection)
                {
                    any_forced = true;
                    break;
                }
            }
            if (!any_forced)
            {
                for (int i = 0; i < state->hand.card_count; i++)
                {
                    state->hand.cards[i]->selected = false;
                }
                int pick = rng_range(RNG_STREAM_BLIND, 0, state->hand.card_count - 1);
                state->hand.cards[pick]->forced_selection = true;
                state->hand.cards[pick]->selected = true;
                state->selected_cards_count = 1;
            }
        }

        if (type == GAME_BLIND_CRIMSON_HEART &&
            state->blind_state.prepped &&
            state->jokers.joker_count > 0)
        {
            int candidates[MAX_JOKERS];
            int cand_count = 0;
            for (int i = 0; i < state->jokers.joker_count; i++)
            {
                struct Joker *j = &state->jokers.jokers[i];
                bool perished = (j->perishable && j->perish_tally <= 0);
                if (!j->debuffed || state->jokers.joker_count < 2)
                {
                    candidates[cand_count++] = i;
                }
                j->debuffed = perished;
            }
            if (cand_count > 0)
            {
                int pick = candidates[rng_range(RNG_STREAM_BLIND, 0, cand_count - 1)];
                state->jokers.jokers[pick].debuffed = true;
            }
        }
    }

    // Note: The Fish's prepped stays true after press_play for the entire draw
    // (blind.lua clears self.prepped = nil at the end of drawn_to_hand, after
    // all cards for that draw have already had stay_flipped checked).
    state->blind_state.prepped = false;
}

int blind_draw_count(const struct GameState *state, int hand_size)
{
    int deck_left = (int)state->current_deck.card_count;
    if (deck_left <= 0) return 0;

    if (!state->blind_state.disabled &&
        blind_current_is_boss(state) &&
        blind_current_type(state) == GAME_BLIND_SERPENT &&
        (state->hands_played_in_round > 0 || state->discards_used_in_round > 0))
    {
        return MIN(3, deck_left);
    }

    int need = hand_size - (int)state->hand.card_count;
    if (need <= 0) return 0;
    return MIN(need, deck_left);
}

int blind_on_press_play(struct GameState *state, struct Card *hook_discarded_out[2])
{
    state->blind_state.triggered = false;

    for (int i = 0; i < state->all_cards.card_count; i++)
    {
        state->all_cards.cards[i].forced_selection = false;
    }

    for (int i = 0; i < state->played_hand.card_count; i++)
    {
        state->played_hand.cards[i]->face_down = false;
        state->played_hand.cards[i]->played_this_ante = true;
    }

    if (state->blind_state.disabled || !blind_current_is_boss(state)) return 0;

    switch (blind_current_type(state))
    {
        case GAME_BLIND_HOOK:
        {
            int discarded = 0;
            for (int k = 0; k < 2 && state->hand.card_count > 0; k++)
            {
                int idx = rng_range(RNG_STREAM_BLIND, 0, state->hand.card_count - 1);
                struct Card *c = state->hand.cards[idx];
                c->selected = false;
                c->face_down = false;
                for (int j = idx + 1; j < state->hand.card_count; j++)
                {
                    state->hand.cards[j - 1] = state->hand.cards[j];
                }
                state->hand.card_count--;
                if (hook_discarded_out != NULL) hook_discarded_out[discarded] = c;
                discarded++;
            }
            state->blind_state.triggered = true;
            return discarded;
        }
        case GAME_BLIND_CRIMSON_HEART:
            if (state->jokers.joker_count > 0)
            {
                state->blind_state.triggered = true;
                state->blind_state.prepped = true;
            }
            return 0;
        case GAME_BLIND_FISH:
            state->blind_state.prepped = true;
            return 0;
        case GAME_BLIND_TOOTH:
            state->wealth -= (int)state->played_hand.card_count;
            state->blind_state.triggered = true;
            return 0;
        default:
            return 0;
    }
}

bool blind_debuff_hand(struct GameState *state,
                       int poker_hand,
                       int played_card_count,
                       const struct PlanetType planets[PLANET_TYPE_COUNT],
                       bool check_only)
{
    if (state->blind_state.disabled || !blind_current_is_boss(state)) return false;

    switch (blind_current_type(state))
    {
        case GAME_BLIND_PSYCHIC:
            if (played_card_count < 5)
            {
                state->blind_state.triggered = true;
                return true;
            }
            return false;

        case GAME_BLIND_EYE:
            if (poker_hand > GAME_POKER_HAND_NONE && poker_hand < GAME_POKER_HAND_COUNT)
            {
                uint32_t bit = 1u << (unsigned)poker_hand;
                if (state->blind_state.eye_hands_played_mask & bit)
                {
                    state->blind_state.triggered = true;
                    return true;
                }
                if (!check_only) state->blind_state.eye_hands_played_mask |= bit;
            }
            return false;

        case GAME_BLIND_MOUTH:
            if (state->blind_state.mouth_only_hand != GAME_POKER_HAND_NONE &&
                state->blind_state.mouth_only_hand != poker_hand)
            {
                state->blind_state.triggered = true;
                return true;
            }
            if (!check_only && state->blind_state.mouth_only_hand == GAME_POKER_HAND_NONE)
            {
                state->blind_state.mouth_only_hand = poker_hand;
            }
            return false;

        case GAME_BLIND_ARM:
            if (poker_hand > GAME_POKER_HAND_NONE &&
                poker_hand < GAME_POKER_HAND_COUNT &&
                state->poker_hand_level[poker_hand] > 1)
            {
                state->blind_state.triggered = true;
                if (!check_only)
                {
                    state->poker_hand_level[poker_hand]--;
                    if (planets != NULL)
                    {
                        for (int i = 0; i < PLANET_TYPE_COUNT; i++)
                        {
                            if (planets[i].poker_hand == poker_hand)
                            {
                                state->poker_hand_base_chips[poker_hand] -= planets[i].chips;
                                state->poker_hand_base_mult[poker_hand] -= planets[i].mult;
                                break;
                            }
                        }
                    }
                }
            }
            return false;

        case GAME_BLIND_OX:
            if (poker_hand == state->blind_state.ox_most_played_hand)
            {
                state->blind_state.triggered = true;
                if (!check_only)
                {
                    state->wealth = 0;
                }
            }
            return false;

        default:
            return false;
    }
}

bool blind_modify_hand(struct GameState *state, double *base_chips, double *base_mult)
{
    if (state->blind_state.disabled || !blind_current_is_boss(state)) return false;

    if (blind_current_type(state) == GAME_BLIND_FLINT)
    {
        *base_chips = MAX(0.0, floor(*base_chips * 0.5 + 0.5));
        *base_mult = MAX(1.0, floor(*base_mult * 0.5 + 0.5));
        state->blind_state.triggered = true;
        return true;
    }
    return false;
}

double blind_effective_score(const struct GameState *state, double ante_base_score)
{
    if (state->blind < 0 || state->blind >= 3) return ante_base_score;
    double mult = (double)state->current_blinds[state->blind].mult;
    double target_mult = state->blind_state.chip_target_mult > 0.0 ? state->blind_state.chip_target_mult : 1.0;
    return ante_base_score * mult * target_mult;
}
