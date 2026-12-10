// Auto actions

#include "global.h"
#include "core/spectral.h"
#include "core/jokers.h"
#include "core/blinds.h"

float g_current_speedup = 1.0f;
int g_score_count = 0;

#define VARIABLE_TIME(t)    ((int)((float)t * g_current_speedup))

#define SPEEDUP_MIN     0.25f
#define SPEEDUP_STEP    0.8f

void inc_score_count()
{
    g_score_count++;
    if (g_score_count % 6 == 0)
    {
        if (g_current_speedup >= SPEEDUP_MIN)
        {
            g_current_speedup *= SPEEDUP_STEP;
            g_current_speedup = MAX(g_current_speedup, SPEEDUP_MIN);
        }
    }
}

bool automated_event_score();
bool automated_event_discard();
bool automated_event_hand_card_swap();
bool automated_event_draw_cards();
bool automated_event_cash_out();
bool automated_event_sort_hand();
bool automated_event_buy_joker();
bool automated_event_sell_joker();
bool automated_event_buy_consumable();
bool automated_event_sell_consumable();
bool automated_event_use_planet();
bool automated_event_use_tarot();
bool automated_event_add_score();
bool automated_event_wait();
bool automated_event_select_blind();
bool automated_event_ceremonial_dagger();
bool automated_event_open_booster();
bool automated_event_add_booster_card();

struct AutomatedEventType
{
    int type;
    bool (*func)(void);
} g_automated_event_types[AUTOMATED_EVENT_COUNT] = {
    { AUTOMATED_EVENT_NONE                , NULL },
    { AUTOMATED_EVENT_SCORE               , automated_event_score },
    { AUTOMATED_EVENT_DISCARD             , automated_event_discard },
    { AUTOMATED_EVENT_HAND_CARD_SWAP      , automated_event_hand_card_swap },
    { AUTOMATED_EVENT_DRAW                , automated_event_draw_cards },
    { AUTOMATED_EVENT_CASH_OUT            , automated_event_cash_out },
    { AUTOMATED_EVENT_SORT_HAND           , automated_event_sort_hand },
    { AUTOMATED_EVENT_BUY_JOKER           , automated_event_buy_joker },
    { AUTOMATED_EVENT_SELL_JOKER          , automated_event_sell_joker },
    { AUTOMATED_EVENT_BUY_CONSUMABLE      , automated_event_buy_consumable },
    { AUTOMATED_EVENT_SELL_CONSUMABLE     , automated_event_sell_consumable },
    { AUTOMATED_EVENT_USE_PLANET          , automated_event_use_planet },
    { AUTOMATED_EVENT_USE_TAROT           , automated_event_use_tarot },
    { AUTOMATED_EVENT_ADD_SCORE           , automated_event_add_score },
    { AUTOMATED_EVENT_WAIT                , automated_event_wait },
    { AUTOMATED_EVENT_SELECT_BLIND        , automated_event_select_blind },
    { AUTOMATED_EVENT_CEREMONIAL_DAGGER   , automated_event_ceremonial_dagger },
    { AUTOMATED_EVENT_OPEN_BOOSTER        , automated_event_open_booster },
    { AUTOMATED_EVENT_ADD_BOOSTER_CARD    , automated_event_add_booster_card }
};

#define AUTO_EVENT_MAX_PARAMS 20

struct AutomatedEvent
{
    int event_id;
    int stage;

    int params[AUTO_EVENT_MAX_PARAMS];
    struct Planet *planet;
    struct Tarot *tarot;
    struct Spectral *spectral;  // set instead of `tarot` when a Spectral is used

    uint32_t frame_count;
};

#define MAX_AUTOMATED_EVENTS 20

struct AutomatedEvent   g_automated_event_stack[MAX_AUTOMATED_EVENTS];
int                     g_automated_event_stack_pos = -1;
struct AutomatedEvent  *g_automated_event = NULL;

void automated_event_inc_stage()
{
    g_automated_event->frame_count = -1;
    g_automated_event->stage++;
}

void automated_event_set_stage(int stage)
{
    g_automated_event->frame_count = -1;
    g_automated_event->stage = stage;
}

// Rich get Richer: running chips never exceed current dollars (vanilla mod_chips)
static void cap_chips(void)
{
    g_game_state.current_base_chips = challenge_cap_chips(challenge_active(), g_game_state.current_base_chips, g_game_state.wealth);
}

int get_scoring_card_index(int n)
{
    int count = 0;
    for(int i = 0; i < g_game_state.played_hand.card_count; i++)
    {
        if (g_game_state.played_hand.cards[i]->selected)
        {
            if (count == n) return i;
            count++;
        }
    }

    return -1;
}

void automated_event_clear()
{
    g_automated_event_stack_pos = -1;
    g_automated_event = NULL;
}

// Scored edition cue (card or joker); vanilla pitches: foil 1.2, holo 1.2*1.58, polychrome 1.2
static void play_edition_sfx(int edition)
{
    switch (edition)
    {
        case CARD_EDITION_FOIL:         audio_play_sfx(SFX_FOIL1, 1.2f); break;
        case CARD_EDITION_HOLOGRAPHIC:  audio_play_sfx(SFX_HOLO, 1.9f); break;
        case CARD_EDITION_POLYCHROME:   audio_play_sfx(SFX_POLYCHROME, 1.2f); break;
        default: break;
    }
}

bool g_automated_event_leave = false;

#define AUTO_EVENT_START() \
    switch(g_automated_event->stage) \
    { \
        case 0:

#define AUTO_EVENT_STAGE() \
        g_automated_event->frame_count = 0; \
    case __LINE__: \
        if (g_automated_event->stage != __LINE__) DEBUG_PRINTF("AUTO EVENT stage %d\n", __LINE__); \
        g_automated_event->stage = __LINE__; \
        if (g_automated_event_leave) \
        { \
            g_automated_event_leave = false; \
            break; \
        }

#define AUTO_EVENT_NAMED_STAGE(name) \
    g_automated_event->frame_count = 0; \
    case __LINE__: \
    STAGE_##name: \
        if (g_automated_event->stage != __LINE__) DEBUG_PRINTF("AUTO EVENT stage " #name "\n"); \
        g_automated_event->stage = __LINE__; \
        if (g_automated_event_leave) \
        { \
            g_automated_event_leave = false; \
            break; \
        }

#define AUTO_EVENT_STAGE_WAIT(duration) \
    if (g_automated_event->stage != __LINE__) DEBUG_PRINTF("AUTO EVENT stage %d\n", __LINE__); \
    g_automated_event->stage = __LINE__; \
    g_automated_event->frame_count = 0; \
    case __LINE__: \
        if (g_automated_event_leave) \
        { \
            g_automated_event_leave = false; \
            break; \
        } \
        { \
            if (g_automated_event->frame_count < duration) \
            { \
                break;\
            }\
        }

#define AUTO_EVENT_GO_TO_STAGE(name) \
    g_automated_event->frame_count = 0; \
    goto STAGE_##name;

#define AUTO_EVENT_GO_TO_END() \
    goto __auto_event_end;

#define AUTO_EVENT_END() \
        g_automated_event->stage = __LINE__; \
        default: \
            if (g_automated_event_leave) \
            { \
                g_automated_event_leave = false; \
                break; \
            } \
            __auto_event_end: \
            { \
                if (g_automated_event == &(g_automated_event_stack[g_automated_event_stack_pos])) \
                { \
                    automated_event_pop(); \
                } \
            } \
    } \
    __auto_event_post_end:

#define AUTO_EVENT_CALL(event_id, num, ...) \
    automated_event_push(event_id, num, __VA_ARGS__); \
    g_automated_event_leave = true;

#define AUTO_EVENT_EXIT_AND_CALL(event_id, num, ...) \
    automated_event_pop(); \
    automated_event_push(event_id, num, __VA_ARGS__); \
    goto __auto_event_post_end;

#define AUTO_EVENT_VAL(id)                              (g_automated_event->params[id])
#define AUTO_EVENT_SET_VAL(id, val)                     g_automated_event->params[id] = (val);
#define AUTO_EVENT_INC(id)                              g_automated_event->params[id]++;
#define AUTO_EVENT_DEC(id)                              g_automated_event->params[id]--;

#define MOVE_TIMESPAN   10
#define SCORE_TIMESPAN  40

#define WAIT_TIMESPAN   0

bool automated_event_wait()
{
    AUTO_EVENT_START()
    AUTO_EVENT_STAGE_WAIT(AUTO_EVENT_VAL(WAIT_TIMESPAN))
    AUTO_EVENT_END()
    return true;
}

struct DrawObject *aux_automated_event_get_card_draw(int card_index, int card_location)
{
    switch(card_location)
    {
        case EVENT_CARD_LOCATION_HAND:
            return &(g_game_state.hand.cards[card_index]->draw);
        case EVENT_CARD_LOCATION_PLAYED:
            return &(g_game_state.played_hand.cards[card_index]->draw);
        case EVENT_CARD_LOCATION_JOKER:
            return &(g_game_state.jokers.jokers[card_index].draw);
        case EVENT_CARD_LOCATION_CONSUMABLES:
            return game_util_get_consumable_draw(&g_game_state.consumables.items[card_index]);
    }
    return NULL;
}

#define ADD_SCORE_PARAM_CHIPS           0
#define ADD_SCORE_PARAM_MULT            1
#define ADD_SCORE_PARAM_MULT_MULT_10    2
#define ADD_SCORE_PARAM_MONEY           3
#define ADD_SCORE_CARD_INDEX            4
#define ADD_SCORE_CARD_LOCATION         5
#define SCORE_PARAM_RELATED_JOKER_INDEX 6

bool automated_event_add_score()
{
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE()
    {
        inc_score_count();

        if (AUTO_EVENT_VAL(ADD_SCORE_PARAM_CHIPS) > 0)
        {
            if (AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX) >= 0)
            {
                event_add_pop_item(aux_automated_event_get_card_draw(AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX), EVENT_CARD_LOCATION_JOKER), VARIABLE_TIME(SCORE_TIMESPAN));
            }
            g_game_state.current_base_chips += AUTO_EVENT_VAL(ADD_SCORE_PARAM_CHIPS);
            cap_chips();
            event_add_show_number(AUTO_EVENT_VAL(ADD_SCORE_PARAM_CHIPS), AUTO_EVENT_VAL(ADD_SCORE_CARD_INDEX), AUTO_EVENT_VAL(ADD_SCORE_CARD_LOCATION), SCORE_NUMBER_ADD_CHIPS, VARIABLE_TIME(SCORE_TIMESPAN));
            event_add_pop_item(aux_automated_event_get_card_draw(AUTO_EVENT_VAL(ADD_SCORE_CARD_INDEX), AUTO_EVENT_VAL(ADD_SCORE_CARD_LOCATION)), VARIABLE_TIME(SCORE_TIMESPAN));
        }
        else
        {
            AUTO_EVENT_GO_TO_STAGE(ADD_SCORE_MULT)
        }
    }

    AUTO_EVENT_STAGE_WAIT(VARIABLE_TIME(SCORE_TIMESPAN))

    AUTO_EVENT_NAMED_STAGE(ADD_SCORE_MULT)
    {
        if (AUTO_EVENT_VAL(ADD_SCORE_PARAM_MULT) > 0)
        {
            if (AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX) >= 0)
            {
                event_add_pop_item(aux_automated_event_get_card_draw(AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX), EVENT_CARD_LOCATION_JOKER), VARIABLE_TIME(SCORE_TIMESPAN));
            }
            g_game_state.current_base_mult += AUTO_EVENT_VAL(ADD_SCORE_PARAM_MULT);
            event_add_show_number(AUTO_EVENT_VAL(ADD_SCORE_PARAM_MULT), AUTO_EVENT_VAL(ADD_SCORE_CARD_INDEX), AUTO_EVENT_VAL(ADD_SCORE_CARD_LOCATION), SCORE_NUMBER_ADD_MULT, VARIABLE_TIME(SCORE_TIMESPAN));
            event_add_pop_item(aux_automated_event_get_card_draw(AUTO_EVENT_VAL(ADD_SCORE_CARD_INDEX), AUTO_EVENT_VAL(ADD_SCORE_CARD_LOCATION)), VARIABLE_TIME(SCORE_TIMESPAN));
        }
        else
        {
            AUTO_EVENT_GO_TO_STAGE(ADD_SCORE_MULT_MULT)
        }
    }

    AUTO_EVENT_STAGE_WAIT(VARIABLE_TIME(SCORE_TIMESPAN))

    AUTO_EVENT_NAMED_STAGE(ADD_SCORE_MULT_MULT)
    {
        if (AUTO_EVENT_VAL(ADD_SCORE_PARAM_MULT_MULT_10) > 0)
        {
            if (AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX) >= 0)
            {
                event_add_pop_item(aux_automated_event_get_card_draw(AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX), EVENT_CARD_LOCATION_JOKER), VARIABLE_TIME(SCORE_TIMESPAN));
            }
            double mult_mult = AUTO_EVENT_VAL(ADD_SCORE_PARAM_MULT_MULT_10) / 100.0;
            g_game_state.current_base_mult *= mult_mult;
            event_add_show_number(mult_mult, AUTO_EVENT_VAL(ADD_SCORE_CARD_INDEX), AUTO_EVENT_VAL(ADD_SCORE_CARD_LOCATION), SCORE_NUMBER_MULT_MULT, VARIABLE_TIME(SCORE_TIMESPAN));
            event_add_pop_item(aux_automated_event_get_card_draw(AUTO_EVENT_VAL(ADD_SCORE_CARD_INDEX), AUTO_EVENT_VAL(ADD_SCORE_CARD_LOCATION)), VARIABLE_TIME(SCORE_TIMESPAN));
        }
        else
        {
            AUTO_EVENT_GO_TO_STAGE(ADD_SCORE_MONEY)
        }
    }

    AUTO_EVENT_STAGE_WAIT(VARIABLE_TIME(SCORE_TIMESPAN))

    AUTO_EVENT_NAMED_STAGE(ADD_SCORE_MONEY)
    {
        if (AUTO_EVENT_VAL(ADD_SCORE_PARAM_MONEY) > 0)
        {
            if (AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX) >= 0)
            {
                event_add_pop_item(aux_automated_event_get_card_draw(AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX), EVENT_CARD_LOCATION_JOKER), VARIABLE_TIME(SCORE_TIMESPAN));
            }
            g_game_state.wealth += AUTO_EVENT_VAL(ADD_SCORE_PARAM_MONEY);
            event_add_show_number(AUTO_EVENT_VAL(ADD_SCORE_PARAM_MONEY), AUTO_EVENT_VAL(ADD_SCORE_CARD_INDEX), AUTO_EVENT_VAL(ADD_SCORE_CARD_LOCATION), SCORE_NUMBER_ADD_MONEY, VARIABLE_TIME(SCORE_TIMESPAN));
            event_add_pop_item(aux_automated_event_get_card_draw(AUTO_EVENT_VAL(ADD_SCORE_CARD_INDEX), AUTO_EVENT_VAL(ADD_SCORE_CARD_LOCATION)), VARIABLE_TIME(SCORE_TIMESPAN));
        }
        else
        {
            AUTO_EVENT_GO_TO_END()
        }
    }

    AUTO_EVENT_STAGE_WAIT(VARIABLE_TIME(SCORE_TIMESPAN))

    AUTO_EVENT_END()

    return true;
}

#define SCORE_PARAM_SCORING_CARD_COUNTER    0
#define SCORE_PARAM_CURRENT_SCORING_CARD    1
#define SCORE_PARAM_CURRENT_JOKER_FOR_CARD  2
#define SCORE_PARAM_HAND_CARD_COUNTER       3
#define SCORE_PARAM_FINAL_JOKER_COUNTER     4
#define SCORE_PARAM_HAND_JOKER_COUNTER      5
#define SCORE_PARAM_HAND_CARD_HAS_SCORED    6
#define SCORE_PARAM_HAND_CARD_REPEAT       7
#define SCORE_PARAM_SCORING_CARD_REPEAT     8
#define SCORE_PARAM_CARD_SETUP_DONE         9
#define SCORE_PARAM_HAND_SETUP_DONE        10
#define SCORE_PARAM_OTHER_JOKER_COUNTER    11
#define SCORE_PARAM_MR_BONES_SAVED         12

// Fill the retrigger source counts (Blueprint/Brainstorm-aware because the
// joker type resolution follows copies).
// Per discarded card (core/jokers.c): Castle, Hit the Road, Yorick, Mail-In Rebate
static void notify_card_discarded(const struct Card *card)
{
    bool smeared = game_util_has_joker_type(JOKER_TYPE_SMEARED_JOKER);
    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
    {
        struct Joker *j = &g_game_state.jokers.jokers[i];
        if (joker_on_card_discarded(j, card, smeared))
        {
            event_add_pop_joker(i, 20);
            if (j->type == JOKER_TYPE_CASTLE)
            {
                event_add_show_text_joker(i, SCORE_NUMBER_TEXT_BLUE, "Upgrade!", 20);
            }
            else if (j->type == JOKER_TYPE_HIT_THE_ROAD)
            {
                char msg[24];
                snprintf(msg, sizeof(msg), "X%g Mult", (double)j->param1 / 100.0);
                event_add_show_text_joker(i, SCORE_NUMBER_TEXT_RED, msg, 20);
            }
            else if (j->type == JOKER_TYPE_YORICK)
            {
                // card.lua:2776 — the discard that fills the counter says Active!, not the new X mult
                event_add_show_text_joker(i, SCORE_NUMBER_TEXT_FILTER, "Active!", 20);
            }
        }
        else if (j->type == JOKER_TYPE_YORICK && !j->debuffed && j->param2 > 0)
        {
            char msg[24];
            snprintf(msg, sizeof(msg), "%d Remaining", j->param2);
            event_add_show_text_joker(i, SCORE_NUMBER_TEXT_FILTER, msg, 20);
        }
        // Mail-In Rebate (balatro_src/card.lua:2738-2747, blueprint_compat = true)
        if (game_util_get_joker_type(i) == JOKER_TYPE_MAIL_IN_REBATE)
        {
            int dollars = joker_mail_in_rebate_dollars(card, game_util_get_joker_param(i));
            if (dollars > 0)
            {
                g_game_state.wealth += dollars;
                event_add_pop_joker(i, 20);
                event_add_show_text_joker(i, SCORE_NUMBER_TEXT_MONEY, "$5", 20);
            }
        }
    }
}

// Campfire grows for every Joker or consumable sold
static void notify_card_sold(void)
{
    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
    {
        if (joker_on_card_sold(&g_game_state.jokers.jokers[i]))
        {
            event_add_pop_joker(i, 20);
            char msg[24];
            snprintf(msg, sizeof(msg), "X%g Mult", game_util_get_joker_param(i) / 100.0);
            event_add_show_text_joker(i, SCORE_NUMBER_TEXT_RED, msg, 20);
        }
    }
}

static void scoring_fill_sources(struct RetriggerSources *sources)
{
    sources->hack = game_util_get_joker_type_count(JOKER_TYPE_HACK);
    sources->dusk = game_util_get_joker_type_count(JOKER_TYPE_DUSK);
    sources->sock_and_buskin = game_util_get_joker_type_count(JOKER_TYPE_SOCK_AND_BUSKIN);
    sources->hanging_chad = game_util_get_joker_type_count(JOKER_TYPE_HANGING_CHAD);
    sources->mime = game_util_get_joker_type_count(JOKER_TYPE_MIME);
    sources->seltzer_active = 0;
    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
    {
        if (game_util_get_joker_type(i) == JOKER_TYPE_SELTZER &&
            game_util_get_joker_param(i) > 0)
        {
            sources->seltzer_active++;
        }
    }
}

bool automated_event_score()
{
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE() // Move cards to played area
    {
        g_current_speedup = powf(SPEEDUP_STEP, (float)(g_settings.speed - 1));
        g_current_speedup = MAX(g_current_speedup, SPEEDUP_MIN);
        g_score_count = 0;
        event_reset_score_sounds();
        g_freeze_cards = true;
        AUTO_EVENT_SET_VAL(SCORE_PARAM_MR_BONES_SAVED, 0)

        game_move_selected_cards_to_played_cards();

        for (int i = 0; i < g_game_state.jokers.joker_count; i++)
        {
            joker_loyalty_on_hand_played(&g_game_state.jokers.jokers[i]);
        }

        // Boss blind press_play triggers (The Hook, Crimson Heart, The Fish, The Tooth,
        // Pillar played_this_ante, Cerulean Bell clear, flip played cards face up)
        struct Card *hook_discarded[2] = { NULL, NULL };
        int hook_count = blind_on_press_play(&g_game_state, hook_discarded);
        if (hook_count > 0)
        {
            // Purple seal & Ramen still trigger on Hook-discarded cards (Burnt Joker does not)
            for (int k = 0; k < hook_count; k++)
            {
                if (hook_discarded[k] != NULL &&
                    !hook_discarded[k]->debuffed &&
                    hook_discarded[k]->seal == CARD_SEAL_PURPLE &&
                    game_util_has_room_in_consumables())
                {
                    event_add_show_text(0, EVENT_CARD_LOCATION_CONSUMABLES, SCORE_NUMBER_TEXT_TAROT, "+1 Tarot", 30);
                    game_add_random_tarot_consumable();
                }
            }
            for (int k = 0; k < hook_count; k++)
            {
                if (hook_discarded[k] != NULL) notify_card_discarded(hook_discarded[k]);
            }
            for (int i = 0; i < g_game_state.jokers.joker_count; i++)
            {
                if (game_util_get_real_joker_type(i) == JOKER_TYPE_RAMEN)
                {
                    if (joker_ramen_on_discard(&g_game_state.jokers.jokers[i], hook_count))
                    {
                        event_add_show_text_joker(i, SCORE_NUMBER_TEXT_FILTER, "Eaten!", 30);
                        game_remove_joker(i);
                        i--;
                        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, -1, 0, 0, MOVE_TIMESPAN);
                    }
                    else
                    {
                        char msg[24];
                        snprintf(msg, sizeof(msg), "-X%g Mult", (double)hook_count * 0.01);
                        event_add_shake_joker(i, 30);
                        event_add_show_text_joker(i, SCORE_NUMBER_TEXT_RED, msg, 30);
                    }
                }
            }
        }

        game_set_hand_y(DRAW_HAND_Y_IN_SCORE);
        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, -1, 0, 0, MOVE_TIMESPAN);
        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_PLAYED, -1, 0, 0, MOVE_TIMESPAN);
    }

    AUTO_EVENT_STAGE_WAIT(MOVE_TIMESPAN * 3)

    AUTO_EVENT_STAGE() // Move scoring cards into position
    {
        game_set_scoring_cards_in_played_hand();

        // Boss blind debuff_hand (The Psychic, The Eye, The Mouth, The Arm, The Ox)
        bool hand_debuffed = blind_debuff_hand(&g_game_state,
                                               g_game_state.current_poker_hand,
                                               g_game_state.played_hand.card_count,
                                               g_planet_types,
                                               false);
        if (hand_debuffed)
        {
            g_game_state.current_base_chips = 0;
            g_game_state.current_base_mult = 0;
            // Matador still pays $8 on a debuffed hand that triggered the Boss Blind
            int matador_pay = joker_matador_dollars(g_game_state.blind_state.triggered);
            if (matador_pay > 0)
            {
                for (int i = 0; i < g_game_state.jokers.joker_count; i++)
                {
                    if (game_util_get_joker_type(i) == JOKER_TYPE_MATADOR)
                    {
                        g_game_state.wealth += matador_pay;
                        event_add_pop_joker(i, VARIABLE_TIME(SCORE_TIMESPAN));
                        event_add_show_number_joker((double)matador_pay, i, SCORE_NUMBER_ADD_MONEY, VARIABLE_TIME(SCORE_TIMESPAN));
                    }
                }
            }
            AUTO_EVENT_GO_TO_STAGE(DISCARD_DEALT_HAND)
        }

        // Refresh base chips/mult in case The Arm lowered this hand's level,
        // then apply The Flint (halve base chips and mult)
        g_game_state.current_base_chips = g_game_state.poker_hand_base_chips[g_game_state.current_poker_hand];
        g_game_state.current_base_mult = g_game_state.poker_hand_base_mult[g_game_state.current_poker_hand];
        blind_modify_hand(&g_game_state, &g_game_state.current_base_chips, &g_game_state.current_base_mult);
        cap_chips();

        if (g_game_state.current_poker_hand == GAME_POKER_HAND_FIVE_OF_A_KIND) g_game_state.five_of_a_kind_enabled = true;
        if (g_game_state.current_poker_hand == GAME_POKER_HAND_FLUSH_FIVE) g_game_state.flush_five_enabled = true;
        if (g_game_state.current_poker_hand == GAME_POKER_HAND_FLUSH_HOUSE) g_game_state.flush_house_enabled = true;
        game_increment_played_poker_hand(g_game_state.current_poker_hand);
        g_game_state.stats.cards_played += g_game_state.scoring_card_count;
        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_PLAYED, -1, 0, 0, MOVE_TIMESPAN);
        g_automated_event->params[SCORE_PARAM_SCORING_CARD_COUNTER] = 0;
        g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT] = 0;
        g_automated_event->params[SCORE_PARAM_CARD_SETUP_DONE] = 0;
        g_automated_event->params[SCORE_PARAM_CURRENT_JOKER_FOR_CARD] = 0;
    }

    AUTO_EVENT_STAGE_WAIT(MOVE_TIMESPAN)

    // *************
    //   Pre-Score
    // *************

    // Pre-scoring (i.e. Vampire Joker, Runner Joker, Square Joker, Green Joker, etc)
    AUTO_EVENT_NAMED_STAGE(SCORE_PRE_SCORE_JOKER)
    {
        switch (game_util_get_joker_type(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD)))
        {
            case JOKER_TYPE_DNA:
            {
                if (g_game_state.played_hand.card_count == 1 && g_game_state.hands_played_in_round == 0)
                {
                    int j_idx = AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD);
                    event_add_pop_joker(j_idx, VARIABLE_TIME(30));
                    event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_BLUE, "Copied!", VARIABLE_TIME(SCORE_TIMESPAN));
                    struct Card *card = game_set_new_card();
                    if (card != NULL)
                    {
                        *card = *g_game_state.played_hand.cards[0];
                        card->selected = false;
                        game_add_card_to_full_deck(card);
                        game_add_card_to_hand(card);
                        card->draw.x = card->draw.initial_x = g_game_state.jokers.jokers[j_idx].draw.x;
                        card->draw.y = card->draw.initial_y = g_game_state.jokers.jokers[j_idx].draw.y;
                        game_sort_hand();
                        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, -1, 0, 0, 10);
                    }
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                }
                break;
            }
            case JOKER_TYPE_VAGABOND:
            {
                if (g_game_state.wealth <= 4 && game_util_has_room_in_consumables())
                {
                    int j_idx = AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD);
                    event_add_pop_joker(j_idx, VARIABLE_TIME(30));
                    event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_TAROT, "+1 Tarot", VARIABLE_TIME(SCORE_TIMESPAN));
                    int excluded_tarots[100];
                    int excluded_tarots_count = 0;
                    for (int j = 0; j < g_game_state.consumables.item_count; j++) { if (g_game_state.consumables.items[j].type == ITEM_TYPE_TAROT) {excluded_tarots[excluded_tarots_count++] = g_game_state.consumables.items[j].tarot.type;} }
                    int tarot_type = game_util_get_new_tarot_type(excluded_tarots, excluded_tarots_count);
                    g_game_state.consumables.items[g_game_state.consumables.item_count].type = ITEM_TYPE_TAROT;
                    game_init_tarot(&(g_game_state.consumables.items[g_game_state.consumables.item_count].tarot), tarot_type, CARD_EDITION_BASE);
                    game_set_object_off_screen(&(g_game_state.consumables.items[g_game_state.consumables.item_count].tarot.draw));
                    g_game_state.consumables.item_count++;
                    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                }
                break;
            }
            case JOKER_TYPE_SUPERPOSITION:
            {
                if (g_game_state.current_poker_hand == GAME_POKER_HAND_STRAIGHT && game_util_has_scoring_cards_rank(CARD_RANK_ACE) && game_util_has_room_in_consumables())
                {
                    int j_idx = AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD);
                    event_add_pop_joker(j_idx, VARIABLE_TIME(30));
                    event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_TAROT, "+1 Tarot", VARIABLE_TIME(SCORE_TIMESPAN));
                    int excluded_tarots[100];
                    int excluded_tarots_count = 0;
                    for (int j = 0; j < g_game_state.consumables.item_count; j++) { if (g_game_state.consumables.items[j].type == ITEM_TYPE_TAROT) {excluded_tarots[excluded_tarots_count++] = g_game_state.consumables.items[j].tarot.type;} }
                    int tarot_type = game_util_get_new_tarot_type(excluded_tarots, excluded_tarots_count);
                    g_game_state.consumables.items[g_game_state.consumables.item_count].type = ITEM_TYPE_TAROT;
                    game_init_tarot(&(g_game_state.consumables.items[g_game_state.consumables.item_count].tarot), tarot_type, CARD_EDITION_BASE);
                    game_set_object_off_screen(&(g_game_state.consumables.items[g_game_state.consumables.item_count].tarot.draw));
                    g_game_state.consumables.item_count++;
                    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                }
                break;
            }
            case JOKER_TYPE_SPACE_JOKER:
            {
                if (game_util_chance_occurs(1, 4))
                {
                    int j_idx = AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD);
                    event_add_pop_joker(j_idx, VARIABLE_TIME(30));
                    event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_FILTER, "Level Up!", VARIABLE_TIME(SCORE_TIMESPAN));
                    int planet_type = game_util_get_planet_type_of_poker_hand(g_game_state.current_poker_hand);
                    g_game_state.poker_hand_base_chips[g_game_state.current_poker_hand] += g_planet_types[planet_type].chips;
                    g_game_state.poker_hand_base_mult[g_game_state.current_poker_hand] += g_planet_types[planet_type].mult;
                    g_game_state.poker_hand_level[g_game_state.current_poker_hand]++;

                    g_game_state.current_base_chips = g_game_state.poker_hand_base_chips[g_game_state.current_poker_hand];
                    g_game_state.current_base_mult = g_game_state.poker_hand_base_mult[g_game_state.current_poker_hand];
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                }
                break;
            }
            case JOKER_TYPE_TO_DO_LIST:
            {
                int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD));
                if (g_game_state.current_poker_hand == param)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 0, 4, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
        }

        switch (game_util_get_real_joker_type(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD)))
        {
            case JOKER_TYPE_SPARE_TROUSERS:
            {
                if (game_util_played_hand_contains_two_pair())
                {
                    int j_idx = AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD);
                    int param = game_util_get_joker_param(j_idx);
                    game_util_set_joker_param(j_idx, param + 1);
                    event_add_pop_joker(j_idx, VARIABLE_TIME(30));
                    event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_RED, "Upgrade!", VARIABLE_TIME(SCORE_TIMESPAN));
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                }
                break;
            }
            case JOKER_TYPE_RIDE_THE_BUS:
            {
                int j_idx = AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD);
                if (game_util_played_hand_contains_scoring_face())
                {
                    int param = game_util_get_joker_param(j_idx);
                    if (param > 0)
                    {
                        game_util_set_joker_param(j_idx, 0);
                        event_add_pop_joker(j_idx, VARIABLE_TIME(30));
                        event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_FILTER, "Reset", VARIABLE_TIME(SCORE_TIMESPAN));
                        AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                    }
                }
                else
                {
                    int param = game_util_get_joker_param(j_idx);
                    game_util_set_joker_param(j_idx, param + 1);
                    event_add_pop_joker(j_idx, VARIABLE_TIME(30));
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                }
                break;
            }
            case JOKER_TYPE_MIDAS_MASK:
            {
                bool used = false;
                for (int i = 0; i < g_game_state.played_hand.card_count; i++)
                {
                    if (g_game_state.played_hand.cards[i]->selected &&
                        game_util_is_card_face(g_game_state.played_hand.cards[i]))
                    {
                        g_game_state.played_hand.cards[i]->enhancement = CARD_ENHANCEMENT_GOLD;
                        event_add_pop_item(&(g_game_state.played_hand.cards[i]->draw), VARIABLE_TIME(30));
                        used = true;
                    }
                }
                if (used)
                {
                    int j_idx = AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD);
                    event_add_pop_joker(j_idx, VARIABLE_TIME(30));
                    event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_MONEY, "Gold", VARIABLE_TIME(SCORE_TIMESPAN));
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                }
                break;
            }
            case JOKER_TYPE_GREEN_JOKER:
            {
                int j_idx = AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD);
                int param = game_util_get_joker_param(j_idx);
                game_util_set_joker_param(j_idx, param + 1);
                event_add_pop_joker(j_idx, 30);
                event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_RED, "+1 Mult", VARIABLE_TIME(SCORE_TIMESPAN));
                break;
            }
            case JOKER_TYPE_VAMPIRE:
            case JOKER_TYPE_OBELISK:
            case JOKER_TYPE_RUNNER:
            case JOKER_TYPE_SQUARE_JOKER:
            {
                // core/jokers.c: Vampire, Obelisk, Runner and Square Joker grow before the hand scores
                int j_idx = AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD);
                struct Joker *jk = &g_game_state.jokers.jokers[j_idx];
                struct Card *vamp_scoring[5];
                int vamp_count = 0;
                for (int sc = 0; sc < g_game_state.played_hand.card_count && vamp_count < 5; sc++)
                {
                    // 1.0.1f: Vampire only strips scoring cards
                    if (g_game_state.played_hand.cards[sc]->selected)
                        vamp_scoring[vamp_count++] = g_game_state.played_hand.cards[sc];
                }
                bool vamp = (jk->type == JOKER_TYPE_VAMPIRE);
                if (joker_on_hand_before(jk,
                                         vamp ? vamp_scoring : g_game_state.played_hand.cards,
                                         vamp ? vamp_count : g_game_state.played_hand.card_count,
                                         game_util_played_hand_contains_straight(),
                                         g_game_state.stats.poker_hands_played,
                                         g_game_state.current_poker_hand))
                {
                    event_add_pop_joker(j_idx, VARIABLE_TIME(30));
                    if (jk->type == JOKER_TYPE_RUNNER || jk->type == JOKER_TYPE_SQUARE_JOKER)
                    {
                        event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_BLUE, "Upgrade!", VARIABLE_TIME(SCORE_TIMESPAN));
                    }
                    else if (jk->type == JOKER_TYPE_VAMPIRE)
                    {
                        char msg[24];
                        snprintf(msg, sizeof(msg), "X%g Mult", (double)jk->param1 / 100.0);
                        event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_RED, msg, VARIABLE_TIME(SCORE_TIMESPAN));
                    }
                    else if (jk->type == JOKER_TYPE_OBELISK && jk->param1 <= 100)
                    {
                        event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_FILTER, "Reset", VARIABLE_TIME(SCORE_TIMESPAN));
                    }
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                }
                break;
            }
        }
    }

    AUTO_EVENT_STAGE()
    {
        g_automated_event->params[SCORE_PARAM_CURRENT_JOKER_FOR_CARD]++;
        if (g_automated_event->params[SCORE_PARAM_CURRENT_JOKER_FOR_CARD] < g_game_state.jokers.joker_count)
        {
            AUTO_EVENT_GO_TO_STAGE(SCORE_PRE_SCORE_JOKER)
        }
    }

    // *************
    //  Score cards
    // *************

    AUTO_EVENT_NAMED_STAGE(SCORE_CARD_SETUP) // Per-card retrigger computation
    {
        g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD] = get_scoring_card_index(g_automated_event->params[SCORE_PARAM_SCORING_CARD_COUNTER]);
        struct Card *card = g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)];

        // Debuffed card: triggers Boss Blind (for Matador) and scores nothing
        if (card->debuffed)
        {
            g_game_state.blind_state.triggered = true;
            event_add_show_text(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, SCORE_NUMBER_TEXT_RED, "Debuffed", VARIABLE_TIME(SCORE_TIMESPAN));
            g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT] = 0;
            g_automated_event->params[SCORE_PARAM_CARD_SETUP_DONE] = 1;
            AUTO_EVENT_GO_TO_STAGE(SCORE_NEXT_CARD)
        }

        if (g_automated_event->params[SCORE_PARAM_CARD_SETUP_DONE] == 0)
        {
            struct RetriggerSources sources;
            scoring_fill_sources(&sources);

            // Vanilla per-card retrigger model (core/scoring.c):
            // red seal, Hack, Dusk, Sock and Buskin, Hanging Chad, Seltzer
            g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT] = scoring_played_card_repeats(card,
                AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD) == game_util_get_index_first_scoring_card(),
                g_game_state.current_hands == 0,
                game_util_is_card_face(card),
                &sources) - 1;
            g_automated_event->params[SCORE_PARAM_CARD_SETUP_DONE] = 1;
        }
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_ADD_CHIPS) // Add chips
    {
        g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD] = get_scoring_card_index(g_automated_event->params[SCORE_PARAM_SCORING_CARD_COUNTER]);

        uint32_t chips = game_util_get_card_chips(g_game_state.played_hand.cards[g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD]]);

        AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, chips, 0, 0, 0, g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD], EVENT_CARD_LOCATION_PLAYED, -1)
    }

    AUTO_EVENT_STAGE() // Enhancements
    {
        g_automated_event->params[SCORE_PARAM_CURRENT_JOKER_FOR_CARD] = 0;
        switch (g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)]->enhancement)
        {
            case CARD_ENHANCEMENT_BONUS:
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 30, 0, 0, 0, g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD], EVENT_CARD_LOCATION_PLAYED, -1)
                break;
            case CARD_ENHANCEMENT_MULT:
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 4, 0, 0, g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD], EVENT_CARD_LOCATION_PLAYED, -1)
                break;
            case CARD_ENHANCEMENT_GLASS:
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 200, 0, g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD], EVENT_CARD_LOCATION_PLAYED, -1)
                break;
            case CARD_ENHANCEMENT_LUCKY:
                {
                    bool has_mult = game_util_chance_occurs(1, 5);
                    bool has_money = game_util_chance_occurs(1, 15);
                    if (has_mult || has_money)
                    {
                        for (int i = 0; i < g_game_state.jokers.joker_count; i++)
                        {
                            if (game_util_get_real_joker_type(i) == JOKER_TYPE_LUCKY_CAT)
                            {
                                g_game_state.jokers.jokers[i].param1 += 25;
                                event_add_pop_joker(i, VARIABLE_TIME(30));
                                event_add_show_text_joker(i, SCORE_NUMBER_TEXT_RED, "Upgrade!", VARIABLE_TIME(SCORE_TIMESPAN));
                            }
                        }
                        AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, (has_mult ? 20 : 0), 0, (has_money ? 20 : 0), AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, -1)
                    }
                }
                break;
            default:
                break;
        }

        // Gold seal: +$3 when the card scores
        if (g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)]->seal == CARD_SEAL_GOLD)
        {
            audio_play_sfx(SFX_GOLD_SEAL, 1.2f);
            AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 0, 3, g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD], EVENT_CARD_LOCATION_PLAYED, -1)
        }
    }

    AUTO_EVENT_STAGE() // Editions
    {
        play_edition_sfx(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)]->edition);
        switch (g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)]->edition)
        {
            case CARD_EDITION_FOIL:
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 50, 0, 0, 0, g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD], EVENT_CARD_LOCATION_PLAYED, -1)
                break;
            case CARD_EDITION_HOLOGRAPHIC:
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 10, 0, 0, g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD], EVENT_CARD_LOCATION_PLAYED, -1)
                break;
            case CARD_EDITION_POLYCHROME:
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 150, 0, g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD], EVENT_CARD_LOCATION_PLAYED, -1)
                break;
            default:
                break;
        }
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_CARD_JOKER) // Joker per card
    {
        switch (game_util_get_joker_type(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD)))
        {
            case JOKER_TYPE_GREEDY_JOKER:
                if (game_util_is_card_suit(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_SUIT_DIAMONDS))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 3, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
                }
                break;
            case JOKER_TYPE_LUSTY_JOKER:
                if (game_util_is_card_suit(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_SUIT_HEARTS))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 3, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
                }
                break;
            case JOKER_TYPE_WRATHFUL_JOKER:
                if (game_util_is_card_suit(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_SUIT_SPADES))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 3, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
                }
                break;
            case JOKER_TYPE_GLUTTONOUS_JOKER:
                if (game_util_is_card_suit(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_SUIT_CLUBS))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 3, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
                }
                break;
            case JOKER_TYPE_8_BALL:
                if (game_util_is_card_rank(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_RANK_8) &&
                    game_util_has_room_in_consumables() &&
                    game_util_chance_occurs(1, 4))
                {
                    int j_idx = AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD);
                    event_add_pop_joker(j_idx, VARIABLE_TIME(30));
                    event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_TAROT, "+1 Tarot", VARIABLE_TIME(SCORE_TIMESPAN));
                    int excluded_tarots[100];
                    int excluded_tarots_count = 0;
                    for (int j = 0; j < g_game_state.consumables.item_count; j++) { if (g_game_state.consumables.items[j].type == ITEM_TYPE_TAROT) {excluded_tarots[excluded_tarots_count++] = g_game_state.consumables.items[j].tarot.type;} }
                    int tarot_type = game_util_get_new_tarot_type(excluded_tarots, excluded_tarots_count);
                    g_game_state.consumables.items[g_game_state.consumables.item_count].type = ITEM_TYPE_TAROT;
                    game_init_tarot(&(g_game_state.consumables.items[g_game_state.consumables.item_count].tarot), tarot_type, CARD_EDITION_BASE);
                    game_set_object_off_screen(&(g_game_state.consumables.items[g_game_state.consumables.item_count].tarot.draw));
                    g_game_state.consumables.item_count++;
                    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                }
                break;
            case JOKER_TYPE_FIBONACCI:
                if (game_util_is_card_rank(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_RANK_ACE) ||
                    game_util_is_card_rank(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_RANK_2) ||
                    game_util_is_card_rank(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_RANK_3) ||
                    game_util_is_card_rank(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_RANK_5) ||
                    game_util_is_card_rank(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_RANK_8))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 8, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
                }
                break;
            case JOKER_TYPE_SCARY_FACE:
                if (game_util_is_card_face(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)]))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 30, 0, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
                }
                break;
            case JOKER_TYPE_EVEN_STEVEN:
                if (game_util_is_card_rank(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_RANK_2) ||
                    game_util_is_card_rank(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_RANK_4) ||
                    game_util_is_card_rank(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_RANK_6) ||
                    game_util_is_card_rank(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_RANK_8) ||
                    game_util_is_card_rank(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_RANK_10))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 4, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
                }
                break;
            case JOKER_TYPE_ODD_TODD:
                if (game_util_is_card_rank(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_RANK_ACE) ||
                    game_util_is_card_rank(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_RANK_3) ||
                    game_util_is_card_rank(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_RANK_5) ||
                    game_util_is_card_rank(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_RANK_7) ||
                    game_util_is_card_rank(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_RANK_9))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 31, 0, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
                }
                break;
            case JOKER_TYPE_SCHOLAR:
                if (game_util_is_card_rank(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_RANK_ACE))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 20, 4, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
                }
                break;
            case JOKER_TYPE_BUSINESS_CARD:
                if (game_util_is_card_face(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)]) && game_util_chance_occurs(1, 2))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 0, 2, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
                }
                break;
            // HACK / DUSK / SOCK_AND_BUSKIN / HANGING_CHAD retriggers are
            // computed once per card in core/scoring.c (SCORE_CARD_SETUP);
            // their "Again!" feedback fires when the card re-scores.
            case JOKER_TYPE_HIKER:
                {
                    struct Card *card = g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)];
                    card->extra_chips += 5;
                    event_add_pop_joker(g_automated_event->params[SCORE_PARAM_CURRENT_JOKER_FOR_CARD], VARIABLE_TIME(SCORE_TIMESPAN));
                    event_add_show_text(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, SCORE_NUMBER_TEXT_BLUE, "Upgrade!", VARIABLE_TIME(SCORE_TIMESPAN));
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(SCORE_TIMESPAN))
                }
                break;
            case JOKER_TYPE_PHOTOGRAPH:
            {
                if (game_util_get_first_scoring_face_card_index() == AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 200, 0, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
                }
                break;
            }
            case JOKER_TYPE_TRIBOULET:
                if (game_util_is_card_rank(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_RANK_KING) ||
                    game_util_is_card_rank(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_RANK_QUEEN))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 200, 0, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
                }
                break;
            // SOCK_AND_BUSKIN / HANGING_CHAD retriggers: see core/scoring.c
            case JOKER_TYPE_WALKIE_TALKIE:
                if (game_util_is_card_rank(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_RANK_10) ||
                    game_util_is_card_rank(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_RANK_4))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 10, 4, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
                }
                break;
            case JOKER_TYPE_SMILEY_FACE:
                if (game_util_is_card_face(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)]))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 5, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
                }
                break;
            case JOKER_TYPE_ROUGH_GEM:
                if (game_util_is_card_suit(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_SUIT_DIAMONDS))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 0, 1, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
                }
                break;
            case JOKER_TYPE_BLOODSTONE:
                if (game_util_chance_occurs(1, 2) && game_util_is_card_suit(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_SUIT_HEARTS))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 150, 0, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
                }
                break;
            case JOKER_TYPE_ARROWHEAD:
                if (game_util_is_card_suit(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_SUIT_SPADES))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 50, 0, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
                }
                break;
            case JOKER_TYPE_ONYX_AGATE:
                if (game_util_is_card_suit(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], CARD_SUIT_CLUBS))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 7, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
                }
                break;
            case JOKER_TYPE_ANCIENT_JOKER:
            {
                int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD));
                if (game_util_is_card_suit(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)], param))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 150, 0, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
                }
                break;
            }
            case JOKER_TYPE_GOLDEN_TICKET:
            {
                if (g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)]->enhancement == CARD_ENHANCEMENT_GOLD)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 0, 4, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
                }
                break;
            }
            case JOKER_TYPE_WEE_JOKER:
                // grows on its own slot only, so a Blueprint/Brainstorm copy (also a WEE_JOKER here) must not
                if (game_util_get_real_joker_type(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD)) == JOKER_TYPE_WEE_JOKER &&
                    joker_on_card_scored(&g_game_state.jokers.jokers[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD)],
                                         g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)]))
                {
                    int j_idx = AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD);
                    event_add_pop_joker(j_idx, VARIABLE_TIME(30));
                    event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_BLUE, "Upgrade!", VARIABLE_TIME(SCORE_TIMESPAN));
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                }
                break;
            default:
                break;
        }
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_CARD_NEXT_JOKER)
    {
        g_automated_event->params[SCORE_PARAM_CURRENT_JOKER_FOR_CARD]++;
        if (g_automated_event->params[SCORE_PARAM_CURRENT_JOKER_FOR_CARD] < g_game_state.jokers.joker_count)
        {
            AUTO_EVENT_GO_TO_STAGE(SCORE_CARD_JOKER)
        }
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_NEXT_CARD) // Move to next card
    {
        if (g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT] > 0)
        {
            // retrigger this scoring card once more (seal/joker sources)
            g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT]--;
            event_add_show_number(0.0, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, SCORE_NUMBER_AGAIN, VARIABLE_TIME(SCORE_TIMESPAN));
            event_add_shake_item(&(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)]->draw), VARIABLE_TIME(SCORE_TIMESPAN));
            AUTO_EVENT_GO_TO_STAGE(SCORE_CARD_SETUP)
        }
        else
        {
            g_automated_event->params[SCORE_PARAM_SCORING_CARD_COUNTER]++;
            g_automated_event->params[SCORE_PARAM_CARD_SETUP_DONE] = 0;
            if (g_automated_event->params[SCORE_PARAM_SCORING_CARD_COUNTER] < g_game_state.scoring_card_count)
            {
                AUTO_EVENT_GO_TO_STAGE(SCORE_CARD_SETUP)
            }
            g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER] = 0;
            g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER] = 0;
            g_automated_event->params[SCORE_PARAM_HAND_SETUP_DONE] = 0;
        }
    }

    // ******************
    //  Score hand cards
    // ******************

    AUTO_EVENT_NAMED_STAGE(SCORE_HAND_SETUP) // Per-held-card retrigger computation
    {
        if (g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER] >= g_game_state.hand.card_count)
        {
            // loop completion is handled inside SCORE_HAND
        }
        else if (g_automated_event->params[SCORE_PARAM_HAND_SETUP_DONE] == 0)
        {
            struct Card *card = g_game_state.hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_HAND_CARD_COUNTER)];
            bool pareidolia = game_util_has_joker_type(JOKER_TYPE_PAREIDOLIA);
            bool has_held_effect = !card->debuffed && (
                card->enhancement == CARD_ENHANCEMENT_STEEL ||
                (game_util_get_joker_type_count(JOKER_TYPE_BARON) > 0 && game_util_is_card_rank(card, CARD_RANK_KING)) ||
                (game_util_get_joker_type_count(JOKER_TYPE_SHOOT_THE_MOON) > 0 && game_util_is_card_rank(card, CARD_RANK_QUEEN)) ||
                (game_util_get_joker_type_count(JOKER_TYPE_RESERVED_PARKING) > 0 && joker_reserved_parking_eligible(card, pareidolia)));

            g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT] = 0;
            if (has_held_effect)
            {
                struct RetriggerSources sources;
                scoring_fill_sources(&sources);
                // Red seal + Mime retrigger held-in-hand abilities
                g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT] = scoring_held_card_repeats(card, &sources) - 1;
            }
            g_automated_event->params[SCORE_PARAM_HAND_SETUP_DONE] = 1;
        }
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_HAND) // Score hand cards
    {
        if (g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER] == g_game_state.hand.card_count)
        {
            g_automated_event->params[SCORE_PARAM_FINAL_JOKER_COUNTER] = 0;
            AUTO_EVENT_GO_TO_STAGE(SCORE_JOKERS)
        }

        g_automated_event->params[SCORE_PARAM_HAND_CARD_HAS_SCORED] = 0;

        struct Card *held_card = g_game_state.hand.cards[g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER]];
        if (held_card->debuffed)
        {
            AUTO_EVENT_GO_TO_STAGE(SCORE_NEXT_CARD_HAND)
        }

        if (held_card->enhancement == CARD_ENHANCEMENT_STEEL)
        {
            AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 150, 0, AUTO_EVENT_VAL(SCORE_PARAM_HAND_CARD_COUNTER), EVENT_CARD_LOCATION_HAND, -1)
            g_automated_event->params[SCORE_PARAM_HAND_CARD_HAS_SCORED] = 1;
        }
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_HAND_CARD_JOKER) // Check each Joker for each card in hand
    {
        if (g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER] >= g_game_state.jokers.joker_count)
        {
            AUTO_EVENT_GO_TO_STAGE(SCORE_NEXT_CARD_HAND)
        }

        struct Card *held_card = g_game_state.hand.cards[g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER]];
        switch(game_util_get_joker_type(g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER]))
        {
            // MIME retriggers are precomputed per card in SCORE_HAND_SETUP
            case JOKER_TYPE_SHOOT_THE_MOON:
            {
                if (game_util_is_card_rank(held_card, CARD_RANK_QUEEN))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 13, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_HAND_CARD_COUNTER), EVENT_CARD_LOCATION_HAND, AUTO_EVENT_VAL(SCORE_PARAM_HAND_JOKER_COUNTER))
                }
                break;
            }
            case JOKER_TYPE_BARON:
            {
                if (game_util_is_card_rank(held_card, CARD_RANK_KING))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 150, 0, AUTO_EVENT_VAL(SCORE_PARAM_HAND_CARD_COUNTER), EVENT_CARD_LOCATION_HAND, AUTO_EVENT_VAL(SCORE_PARAM_HAND_JOKER_COUNTER))
                }
                break;
            }
            case JOKER_TYPE_RESERVED_PARKING:
            {
                if (joker_reserved_parking_eligible(held_card, game_util_has_joker_type(JOKER_TYPE_PAREIDOLIA)) &&
                    game_util_chance_occurs(1, 2))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 0, 1, AUTO_EVENT_VAL(SCORE_PARAM_HAND_CARD_COUNTER), EVENT_CARD_LOCATION_HAND, AUTO_EVENT_VAL(SCORE_PARAM_HAND_JOKER_COUNTER))
                }
                break;
            }
        }
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_HAND_CARD_NEXT_JOKER) // Move to next Joker for each card in hand
    {
        g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER]++;
        AUTO_EVENT_GO_TO_STAGE(SCORE_HAND_CARD_JOKER)
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_NEXT_CARD_HAND) // Move to next hand card
    {
        g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER] = 0;
        if (g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT] > 0)
        {
            // retrigger this held card's ability once more (red seal / Mime)
            g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT]--;
            event_add_show_number(0.0, AUTO_EVENT_VAL(SCORE_PARAM_HAND_CARD_COUNTER), EVENT_CARD_LOCATION_HAND, SCORE_NUMBER_AGAIN, VARIABLE_TIME(SCORE_TIMESPAN));
            event_add_shake_item(&(g_game_state.hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_HAND_CARD_COUNTER)]->draw), VARIABLE_TIME(SCORE_TIMESPAN));
            AUTO_EVENT_GO_TO_STAGE(SCORE_HAND_SETUP)
        }
        else
        {
            g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER]++;
            g_automated_event->params[SCORE_PARAM_HAND_SETUP_DONE] = 0;
            AUTO_EVENT_GO_TO_STAGE(SCORE_HAND_SETUP)
        }
    }

    // **************
    //  Score jokers
    // **************

    AUTO_EVENT_NAMED_STAGE(SCORE_JOKERS) // Score Jokers
    {
        if (g_automated_event->params[SCORE_PARAM_FINAL_JOKER_COUNTER] == g_game_state.jokers.joker_count)
        {
            AUTO_EVENT_SET_VAL(SCORE_PARAM_OTHER_JOKER_COUNTER, 0)
            AUTO_EVENT_GO_TO_STAGE(SCORE_OBSERVATORY)
        }

        switch (game_util_get_joker_type(g_automated_event->params[SCORE_PARAM_FINAL_JOKER_COUNTER]))
        {
            case JOKER_TYPE_JOKER:
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 4, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                break;
            case JOKER_TYPE_JOLLY_JOKER:
                if (game_util_played_hand_contains_pair())
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 8, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            case JOKER_TYPE_ZANY_JOKER:
                if (game_util_played_hand_contains_three_of_a_kind())
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 12, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            case JOKER_TYPE_MAD_JOKER:
                if(game_util_played_hand_contains_two_pair())
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 10, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            case JOKER_TYPE_CRAZY_JOKER:
                if(game_util_played_hand_contains_straight())
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 12, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            case JOKER_TYPE_DROLL_JOKER:
                if(game_util_played_hand_contains_flush())
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 10, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            case JOKER_TYPE_SLY_JOKER:
                if(game_util_played_hand_contains_pair())
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 50, 0, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            case JOKER_TYPE_WILY_JOKER:
                if(game_util_played_hand_contains_three_of_a_kind())
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 100, 0, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            case JOKER_TYPE_CLEVER_JOKER:
                if(game_util_played_hand_contains_two_pair())
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 80, 0, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            case JOKER_TYPE_DEVIOUS_JOKER:
                if(game_util_played_hand_contains_straight())
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 100, 0, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            case JOKER_TYPE_CRAFTY_JOKER:
                if(game_util_played_hand_contains_flush())
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 80, 0, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            case JOKER_TYPE_BLACKBOARD:
                if (joker_blackboard_active(g_game_state.hand.cards, g_game_state.hand.card_count, game_util_has_joker_type(JOKER_TYPE_SMEARED_JOKER)))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 300, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            case JOKER_TYPE_FLOWERPOT:
            case JOKER_TYPE_SEEING_DOUBLE:
            {
                struct Card *scoring[MAX_CARDS];
                int scoring_count = 0;
                for (int i = 0; i < g_game_state.played_hand.card_count; i++)
                {
                    if (g_game_state.played_hand.cards[i]->selected) scoring[scoring_count++] = g_game_state.played_hand.cards[i];
                }
                bool smeared = game_util_has_joker_type(JOKER_TYPE_SMEARED_JOKER);
                bool flower_pot = game_util_get_joker_type(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER)) == JOKER_TYPE_FLOWERPOT;
                if (flower_pot ? joker_flower_pot_active(scoring, scoring_count, smeared) : joker_seeing_double_active(scoring, scoring_count, smeared))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, flower_pot ? 300 : 200, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_BOOTSTRAPS:
            {
                int mult = joker_bootstraps_mult(g_game_state.wealth);
                if (mult > 0)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, mult, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_SEANCE:
                // "If poker hand is a Straight Flush, create a random Spectral card"
                if (g_game_state.current_poker_hand == GAME_POKER_HAND_STRAIGHT_FLUSH && game_util_has_room_in_consumables())
                {
                    int j_idx = AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER);
                    event_add_pop_joker(j_idx, VARIABLE_TIME(30));
                    event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_SPECTRAL, "+1 Spectral", VARIABLE_TIME(SCORE_TIMESPAN));
                    game_add_random_spectral_consumable();
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                }
                break;
            case JOKER_TYPE_HALF_JOKER:
                if(g_game_state.played_hand.card_count <= 3)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 20, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            case JOKER_TYPE_JOKER_STENCIL:
            {
                // Vanilla: X1 per empty Joker slot, counting this card's slot
                double mult = (double)((g_game_state.joker_slots + g_game_state.jokers.negative_count) - g_game_state.jokers.joker_count + 1);
                if (mult < 1.0) mult = 1.0;
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, (int)(mult * 100), 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                break;
            }
            case JOKER_TYPE_BANNER:
            {
                if (g_game_state.current_discards > 0)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 30 * g_game_state.current_discards, 0, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_MYSTIC_SUMMIT:
            {
                if (g_game_state.current_discards == 0)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 15, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_MISPRINT:
            {
                int mult = game_util_rand(0, 23);
                if (mult > 0)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, mult, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_RAISED_FIST:
            {
                int rank = game_util_get_lowest_rank_held_in_hand();
                if (rank > -1)
                {
                    int mult = (rank + 2) * 2;
                    if (rank == CARD_RANK_ACE) mult = 11 * 2;
                    if (rank >= CARD_RANK_JACK && rank <= CARD_RANK_KING) mult = 10 * 2;
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, mult, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_ABSTRACT_JOKER:
            {
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 3 * g_game_state.jokers.joker_count, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                break;
            }
            case JOKER_TYPE_CEREMONIAL_DAGGER:
            {
                int mult = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
                if (mult > 0)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, mult, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_BLUE_JOKER:
            {
                if (g_game_state.current_deck.card_count > 0)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, g_game_state.current_deck.card_count * 2, 0, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_GROS_MICHEL:
            {
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 15, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                break;
            }
            case JOKER_TYPE_CAVENDISH:
            {
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 300, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                break;
            }
            case JOKER_TYPE_SUPERNOVA:
            {
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, g_game_state.stats.poker_hands_played[g_game_state.current_poker_hand], 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                break;
            }
            case JOKER_TYPE_STEEL_JOKER:
            {
                // balatro_src/game.lua:400: X0.2 Mult per Steel Card in the full deck
                int steel = joker_count_enhanced(&g_game_state.full_deck, CARD_ENHANCEMENT_STEEL);
                if (steel > 0)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 100 + 20 * steel, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_STONE_JOKER:
            {
                // 1.0.1: +25 Chips per Stone Card in the full deck
                int stones = joker_count_enhanced(&g_game_state.full_deck, CARD_ENHANCEMENT_STONE);
                if (stones > 0)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 25 * stones, 0, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_GLASS_JOKER:
            case JOKER_TYPE_CONSTELLATION:
            case JOKER_TYPE_VAMPIRE:
            case JOKER_TYPE_HOLOGRAM:
            case JOKER_TYPE_OBELISK:
            case JOKER_TYPE_CAMPFIRE:
            case JOKER_TYPE_HIT_THE_ROAD:
            case JOKER_TYPE_CANIO:
            case JOKER_TYPE_YORICK:
            {
                // X-mult stored x100, starts at X1; the hooks in core/jokers.c grow it
                int xmult = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
                if (xmult > 100)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, xmult, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_RUNNER:
            case JOKER_TYPE_SQUARE_JOKER:
            case JOKER_TYPE_WEE_JOKER:
            case JOKER_TYPE_CASTLE:
            {
                int chips = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
                if (chips > 0)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, chips, 0, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_EROSION:
            {
                int mult = joker_erosion_mult(deck_starting_size(g_game_state.selected_deck), g_game_state.full_deck.card_count);
                if (mult > 0)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, mult, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_LOYALTY_CARD:
                if (joker_loyalty_active(game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER))))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 400, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            case JOKER_TYPE_BULL:
            {
                if (g_game_state.wealth > 0)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, g_game_state.wealth * 2, 0, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_POPCORN:
            {
                int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
                if (param > 0)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, param * 4, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_SPARE_TROUSERS:
            {
                int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
                if (param > 0)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, param * 2, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_ACROBAT:
            {
                if (g_game_state.current_hands == 0)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 300, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_SWASHBUCKLER:
            {
                int value = 0;
                for (int i = 0; i < g_game_state.jokers.joker_count; i++)
                {
                    if (i != AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER))
                    {
                        value += game_util_get_joker_sell_price(&(g_game_state.jokers.jokers[i]));
                    }
                }
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, value, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                break;
            }
            case JOKER_TYPE_THE_DUO:
            {
                if (game_util_played_hand_contains_pair())
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 200, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_THE_TRIO:
            {
                if (game_util_played_hand_contains_three_of_a_kind())
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 300, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_THE_FAMILY:
            {
                if (game_util_played_hand_contains_four_of_a_kind())
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 400, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_THE_ORDER:
            {
                if (game_util_played_hand_contains_straight())
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 300, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_THE_TRIBE:
            {
                if (game_util_played_hand_contains_flush())
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 200, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_RIDE_THE_BUS:
            {
                int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
                if (param > 0)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, param, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_ICE_CREAM:
            {
                int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
                if (param > 0)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, param * 5, 0, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_STUNTMAN:
            {
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 250, 0, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                break;
            }
            case JOKER_TYPE_FORTUNE_TELLER:
            {
                int mult = joker_fortune_teller_mult(g_game_state.tarots_used);
                if (mult > 0)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, mult, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_LUCKY_CAT:
            {
                int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
                if (param > 100)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, param, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_GREEN_JOKER:
            {
                int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
                if (param > 0)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, param, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_CARD_SHARP:
            {
                if (joker_card_sharp_active(g_game_state.poker_hands_played_this_round[g_game_state.current_poker_hand]))
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 300, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_FLASH_CARD:
            {
                int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
                if (param > 0)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, param, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_RAMEN:
            {
                int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
                if (param > 100)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, param, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_MATADOR:
            {
                int dollars = joker_matador_dollars(g_game_state.blind_state.triggered);
                if (dollars > 0)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 0, dollars, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_THROWBACK:
            {
                int mult_x100 = tag_throwback_mult_x100(g_game_state.skips);
                if (mult_x100 > 100)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, mult_x100, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_MADNESS:
            {
                int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
                if (param > 100)
                {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, param, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            default:
                break;
        }
    }

    AUTO_EVENT_STAGE() // Joker Editions
    {
        int j_idx = AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER);
        AUTO_EVENT_SET_VAL(SCORE_PARAM_OTHER_JOKER_COUNTER, 0)
        if (!g_game_state.jokers.jokers[j_idx].debuffed)
        {
            play_edition_sfx(g_game_state.jokers.jokers[j_idx].edition);
            switch (g_game_state.jokers.jokers[j_idx].edition)
            {
                case CARD_EDITION_FOIL:
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 50, 0, 0, 0, j_idx, EVENT_CARD_LOCATION_JOKER, -1)
                    break;
                case CARD_EDITION_HOLOGRAPHIC:
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 10, 0, 0, j_idx, EVENT_CARD_LOCATION_JOKER, -1)
                    break;
                case CARD_EDITION_POLYCHROME:
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 150, 0, j_idx, EVENT_CARD_LOCATION_JOKER, -1)
                    break;
                default:
                    break;
            }
        }
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_OTHER_JOKERS) // Baseball Card (other_joker pass, vanilla order)
    {
        int target_idx = AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER);
        int other_idx = AUTO_EVENT_VAL(SCORE_PARAM_OTHER_JOKER_COUNTER);
        if (g_joker_types[g_game_state.jokers.jokers[target_idx].type].rarity != JOKER_RARITY_UNCOMMON ||
            other_idx >= g_game_state.jokers.joker_count)
        {
            AUTO_EVENT_GO_TO_STAGE(SCORE_NEXT_JOKER)
        }

        if (other_idx != target_idx &&
            game_util_get_joker_type(other_idx) == JOKER_TYPE_BASEBALL_CARD)
        {
            AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 150, 0, target_idx, EVENT_CARD_LOCATION_JOKER, other_idx)
        }
    }

    AUTO_EVENT_STAGE()
    {
        AUTO_EVENT_INC(SCORE_PARAM_OTHER_JOKER_COUNTER)
        AUTO_EVENT_GO_TO_STAGE(SCORE_OTHER_JOKERS)
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_NEXT_JOKER) // Go to next Joker
    {
        g_automated_event->params[SCORE_PARAM_FINAL_JOKER_COUNTER]++;
        AUTO_EVENT_GO_TO_STAGE(SCORE_JOKERS)
    }

    // Observatory voucher: each held Planet matching the played hand gives X1.5 Mult
    AUTO_EVENT_NAMED_STAGE(SCORE_OBSERVATORY)
    {
        int c_idx = AUTO_EVENT_VAL(SCORE_PARAM_OTHER_JOKER_COUNTER);
        if (c_idx >= g_game_state.consumables.item_count)
        {
            // Plasma Deck balances Chips and Mult after all scoring modifiers
            deck_plasma_balance(&g_game_state, &g_game_state.current_base_chips, &g_game_state.current_base_mult);
            cap_chips();

            if (g_game_state.score + g_game_state.current_base_chips * g_game_state.current_base_mult < game_get_current_blind_score())
            {
                AUTO_EVENT_SET_VAL(SCORE_PARAM_SCORING_CARD_COUNTER, 0)
                AUTO_EVENT_GO_TO_STAGE(CHECK_GLASS_CARDS)
            }
            else
            {
                g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER] = 0;
                g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER] = 0;
                g_automated_event->params[SCORE_PARAM_HAND_SETUP_DONE] = 0;
                AUTO_EVENT_GO_TO_STAGE(SCORE_HAND_2_SETUP)
            }
        }

        if (voucher_observatory_matches(&g_game_state, c_idx, g_game_state.current_poker_hand))
        {
            g_game_state.current_base_mult *= 1.5;
            event_add_pop_item(game_util_get_consumable_draw(&g_game_state.consumables.items[c_idx]), VARIABLE_TIME(SCORE_TIMESPAN));
            event_add_show_text(c_idx, EVENT_CARD_LOCATION_CONSUMABLES, SCORE_NUMBER_TEXT_RED, "X1.5 Mult", VARIABLE_TIME(SCORE_TIMESPAN));
            AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(SCORE_TIMESPAN))
        }
    }

    AUTO_EVENT_STAGE()
    {
        AUTO_EVENT_INC(SCORE_PARAM_OTHER_JOKER_COUNTER)
        AUTO_EVENT_GO_TO_STAGE(SCORE_OBSERVATORY)
    }

    // ***************************************
    //  Process cards in hand at end of round
    //  Score hand cards #2
    // ***************************************

    AUTO_EVENT_NAMED_STAGE(SCORE_HAND_2_SETUP) // end-of-round held-card retriggers
    {
        if (g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER] >= g_game_state.hand.card_count)
        {
            // completion handled inside SCORE_HAND_2
        }
        else if (g_automated_event->params[SCORE_PARAM_HAND_SETUP_DONE] == 0)
        {
            struct Card *card = g_game_state.hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_HAND_CARD_COUNTER)];
            // end-of-round held effects: Gold card $3, Blue seal planet (skip if debuffed)
            bool has_held_effect = !card->debuffed && (card->enhancement == CARD_ENHANCEMENT_GOLD || card->seal == CARD_SEAL_BLUE);

            g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT] = 0;
            if (has_held_effect)
            {
                struct RetriggerSources sources;
                scoring_fill_sources(&sources);
                // Red seal + Mime retrigger these end-of-round effects
                g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT] = scoring_held_card_repeats(card, &sources) - 1;
            }
            g_automated_event->params[SCORE_PARAM_HAND_SETUP_DONE] = 1;
        }
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_HAND_2) // Score hand cards
    {
        if (g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER] == g_game_state.hand.card_count)
        {
            AUTO_EVENT_SET_VAL(SCORE_PARAM_SCORING_CARD_COUNTER, 0)
            AUTO_EVENT_GO_TO_STAGE(CHECK_GLASS_CARDS)
        }

        g_automated_event->params[SCORE_PARAM_HAND_CARD_HAS_SCORED] = 0;

        struct Card *held_card = g_game_state.hand.cards[g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER]];
        if (held_card->debuffed)
        {
            AUTO_EVENT_GO_TO_STAGE(SCORE_NEXT_CARD_HAND_2)
        }

        // Gold enhancement: +$3 held at end of round
        if (held_card->enhancement == CARD_ENHANCEMENT_GOLD)
        {
            AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 0, 3, AUTO_EVENT_VAL(SCORE_PARAM_HAND_CARD_COUNTER), EVENT_CARD_LOCATION_HAND, -1)
            g_automated_event->params[SCORE_PARAM_HAND_CARD_HAS_SCORED] = 1;
        }

        // Blue seal: create the Planet of the final played poker hand
        // (1.0.1 behavior; requires a free consumable slot)
        if (held_card->seal == CARD_SEAL_BLUE &&
            game_util_has_room_in_consumables())
        {
            int planet = game_util_get_planet_type_of_poker_hand(g_game_state.current_poker_hand);
            if (planet >= 0)
            {
                g_game_state.consumables.items[g_game_state.consumables.item_count].type = ITEM_TYPE_PLANET;
                game_init_planet(&(g_game_state.consumables.items[g_game_state.consumables.item_count].planet), planet, CARD_EDITION_BASE);
                game_set_object_off_screen(&(g_game_state.consumables.items[g_game_state.consumables.item_count].planet.draw));
                g_game_state.consumables.item_count++;
                event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
                event_add_shake_item(&(g_game_state.hand.cards[g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER]]->draw), VARIABLE_TIME(SCORE_TIMESPAN));
                event_add_show_text(AUTO_EVENT_VAL(SCORE_PARAM_HAND_CARD_COUNTER), EVENT_CARD_LOCATION_HAND, SCORE_NUMBER_TEXT_PLANET, "+1 Planet", VARIABLE_TIME(SCORE_TIMESPAN));
                g_automated_event->params[SCORE_PARAM_HAND_CARD_HAS_SCORED] = 1;
            }
        }
    }

    AUTO_EVENT_STAGE_WAIT(VARIABLE_TIME(SCORE_TIMESPAN))

    AUTO_EVENT_NAMED_STAGE(SCORE_NEXT_CARD_HAND_2) // Move to next hand card
    {
        if (g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT] > 0)
        {
            // retrigger this held card's end-of-round effect (red seal / Mime)
            g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT]--;
            event_add_show_number(0.0, AUTO_EVENT_VAL(SCORE_PARAM_HAND_CARD_COUNTER), EVENT_CARD_LOCATION_HAND, SCORE_NUMBER_AGAIN, VARIABLE_TIME(SCORE_TIMESPAN));
            event_add_shake_item(&(g_game_state.hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_HAND_CARD_COUNTER)]->draw), VARIABLE_TIME(SCORE_TIMESPAN));
            AUTO_EVENT_GO_TO_STAGE(SCORE_HAND_2)
        }
        else
        {
            g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER]++;
            g_automated_event->params[SCORE_PARAM_HAND_SETUP_DONE] = 0;
            AUTO_EVENT_GO_TO_STAGE(SCORE_HAND_2_SETUP)
        }
    }

    // ********************
    //  Check glass cards & Sixth Sense
    // ********************

    AUTO_EVENT_NAMED_STAGE(CHECK_GLASS_CARDS)
    {
        // Sixth Sense: if first hand of round is a single 6, destroy it and create a Spectral
        if (g_automated_event->params[SCORE_PARAM_SCORING_CARD_COUNTER] == 0 &&
            game_util_get_real_joker_type_count(JOKER_TYPE_SIXTH_SENSE) > 0 &&
            joker_sixth_sense_triggers(g_game_state.hands_played_in_round,
                                       g_game_state.played_hand.cards,
                                       g_game_state.played_hand.card_count))
        {
            for (int i = 0; i < g_game_state.jokers.joker_count; i++)
            {
                if (game_util_get_real_joker_type(i) == JOKER_TYPE_SIXTH_SENSE)
                {
                    event_add_pop_joker(i, VARIABLE_TIME(SCORE_TIMESPAN));
                    if (game_util_has_room_in_consumables())
                    {
                        event_add_show_text_joker(i, SCORE_NUMBER_TEXT_SPECTRAL, "+1 Spectral", VARIABLE_TIME(SCORE_TIMESPAN));
                        game_add_random_spectral_consumable();
                    }
                    break;
                }
            }
            game_remove_card_from_full_deck(g_game_state.played_hand.cards[0]);
            game_remove_card_from_played_hand(0);
            AUTO_EVENT_GO_TO_STAGE(DISCARD_DEALT_HAND)
        }

        if (g_game_state.scoring_card_count <= 0)
        {
            AUTO_EVENT_GO_TO_STAGE(DISCARD_DEALT_HAND)
        }

        g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD] = get_scoring_card_index(g_automated_event->params[SCORE_PARAM_SCORING_CARD_COUNTER]);

        struct Card *sc = g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)];
        if (!sc->debuffed && sc->enhancement == CARD_ENHANCEMENT_GLASS)
        {
            if (game_util_chance_occurs(1, 4))
            {
                game_remove_card_from_full_deck(sc);   // also grows Glass Joker / Caino
                game_remove_card_from_played_hand(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD));
                g_automated_event->params[SCORE_PARAM_SCORING_CARD_COUNTER]--;
            }
        }
    }

    AUTO_EVENT_STAGE()
    {
        g_automated_event->params[SCORE_PARAM_SCORING_CARD_COUNTER]++;
        if (g_automated_event->params[SCORE_PARAM_SCORING_CARD_COUNTER] < g_game_state.scoring_card_count)
        {
            AUTO_EVENT_GO_TO_STAGE(CHECK_GLASS_CARDS)
        }
        // Double or Nothing: every scored card stays debuffed for the rest of the run
        if (challenge_debuff_played_cards(challenge_active()))
            for (int i = 0; i < g_game_state.played_hand.card_count; i++)
                if (g_game_state.played_hand.cards[i]->selected)
                    g_game_state.played_hand.cards[i]->perma_debuff = g_game_state.played_hand.cards[i]->debuffed = true;
    }

    // ********************
    //  Discard dealt hand
    // ********************

    AUTO_EVENT_NAMED_STAGE(DISCARD_DEALT_HAND) // Discard dealt hand
    {
        g_game_state.score += g_game_state.current_base_chips * g_game_state.current_base_mult;
        g_game_state.current_poker_hand = GAME_POKER_HAND_NONE;
        g_game_state.current_base_chips = 0;
        g_game_state.current_base_mult = 0;

        for(int i = 0; i < g_game_state.played_hand.card_count; i++)
        {
            struct Card *card = g_game_state.played_hand.cards[i];
            event_add(EVENT_MOVE_CARD, 0, EVENT_CARD_LOCATION_PLAYED, i, SCREEN_WIDTH + 10, card->draw.y, 20);
        }
    }

    AUTO_EVENT_STAGE_WAIT(20)

    // ****************
    //  Move hand back
    // ****************

    AUTO_EVENT_STAGE() // Move hand back
    {
        game_ingame_discard_played_hand();

        game_set_hand_y(DRAW_HAND_Y);
        game_set_card_hand_initial_positions();
        game_set_card_hand_final_positions();
        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, -1, 0, 0, MOVE_TIMESPAN);

        AUTO_EVENT_SET_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER, 0)
    }

    AUTO_EVENT_STAGE_WAIT(MOVE_TIMESPAN)

    AUTO_EVENT_NAMED_STAGE(SCORE_END_PLAYED_HAND_JOKERS)
    {
        if (AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER) == g_game_state.jokers.joker_count)
        {
            AUTO_EVENT_GO_TO_STAGE(SCORE_CHECK_IF_END_ROUND)
        }

        switch (game_util_get_real_joker_type(g_automated_event->params[SCORE_PARAM_FINAL_JOKER_COUNTER]))
        {
            case JOKER_TYPE_ICE_CREAM:
            case JOKER_TYPE_SELTZER:
            {
                int idx = AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER);
                int jtype = g_game_state.jokers.jokers[idx].type;
                int param = g_game_state.jokers.jokers[idx].param1;
                if (param > 0)
                {
                    game_util_set_joker_param(idx, param - 1);
                    if (param - 1 == 0)
                    {
                        event_add_show_text_joker(idx, jtype == JOKER_TYPE_ICE_CREAM ? SCORE_NUMBER_TEXT_BLUE : SCORE_NUMBER_TEXT_FILTER,
                                                  jtype == JOKER_TYPE_ICE_CREAM ? "Melted!" : "Drank!", SCORE_TIMESPAN);
                        game_remove_joker(idx);
                        AUTO_EVENT_DEC(SCORE_PARAM_FINAL_JOKER_COUNTER)
                        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, -1, 0, 0, MOVE_TIMESPAN);
                    }
                    else
                    {
                        event_add_shake_joker(idx, SCORE_TIMESPAN);
                        if (jtype == JOKER_TYPE_ICE_CREAM)
                        {
                            event_add_show_text_joker(idx, SCORE_NUMBER_TEXT_BLUE, "-5", SCORE_TIMESPAN);
                        }
                        else
                        {
                            char msg[24];
                            snprintf(msg, sizeof(msg), "%d Remaining", param - 1);
                            event_add_show_text_joker(idx, SCORE_NUMBER_TEXT_FILTER, msg, SCORE_TIMESPAN);
                        }
                    }
                }
                break;
            }
        }
    }

    AUTO_EVENT_STAGE() // Go to next Joker
    {
        g_automated_event->params[SCORE_PARAM_FINAL_JOKER_COUNTER]++;
        AUTO_EVENT_GO_TO_STAGE(SCORE_END_PLAYED_HAND_JOKERS)
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_CHECK_IF_END_ROUND)
    {
        g_game_state.hands_played_in_round++;
        g_game_state.stats.hands_played_total++;
        AUTO_EVENT_SET_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER, 0)
        if (g_game_state.current_hands > 0 && g_game_state.score < game_get_current_blind_score())
        {
            int to_draw = blind_draw_count(&g_game_state, game_util_get_hand_size());
            if (to_draw > 0)
            {
                AUTO_EVENT_EXIT_AND_CALL(AUTOMATED_EVENT_DRAW, 1, to_draw);
            }
            else
            {
                blind_on_drawn_to_hand(&g_game_state);
                AUTO_EVENT_GO_TO_END()
            }
        }

        // Mr. Bones: if out of hands and below target, saves if score >= 25% of target
        if (g_game_state.score < game_get_current_blind_score() &&
            g_game_state.current_hands == 0 &&
            joker_mr_bones_saves(g_game_state.score, game_get_current_blind_score()))
        {
            for (int i = 0; i < g_game_state.jokers.joker_count; i++)
            {
                if (game_util_get_real_joker_type(i) == JOKER_TYPE_MR_BONES)
                {
                    event_add_show_text_joker(i, SCORE_NUMBER_TEXT_RED, "Saved!", SCORE_TIMESPAN);
                    game_remove_joker(i);
                    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, -1, 0, 0, MOVE_TIMESPAN);
                    AUTO_EVENT_SET_VAL(SCORE_PARAM_MR_BONES_SAVED, 1)
                    break;
                }
            }
        }
    }

    // Go through the Jokers and execute the end of round events
    AUTO_EVENT_NAMED_STAGE(SCORE_END_ROUND_JOKERS)
    {
        if (AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER) == g_game_state.jokers.joker_count)
        {
            AUTO_EVENT_GO_TO_STAGE(END_ROUND)
        }

        bool round_won = (g_game_state.score >= game_get_current_blind_score()) ||
                         (AUTO_EVENT_VAL(SCORE_PARAM_MR_BONES_SAVED) != 0);
        int j_idx = AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER);

        switch (game_util_get_real_joker_type(j_idx))
        {
            case JOKER_TYPE_GROS_MICHEL:
            {
                if (round_won)
                {
                    if (game_util_chance_occurs(1, 6))
                    {
                        event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_FILTER, "Extinct!", SCORE_TIMESPAN);
                        game_remove_joker(j_idx);
                        AUTO_EVENT_DEC(SCORE_PARAM_FINAL_JOKER_COUNTER)
                        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, -1, 0, 0, MOVE_TIMESPAN);
                        g_joker_types[JOKER_TYPE_CAVENDISH].enabled = true;
                    }
                    else
                    {
                        event_add_pop_joker(j_idx, SCORE_TIMESPAN);
                        event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_FILTER, "Safe!", SCORE_TIMESPAN);
                    }
                }
                break;
            }
            case JOKER_TYPE_CAVENDISH:
            {
                if (round_won)
                {
                    if (game_util_chance_occurs(1, 1000))
                    {
                        event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_FILTER, "Extinct!", SCORE_TIMESPAN);
                        game_remove_joker(j_idx);
                        AUTO_EVENT_DEC(SCORE_PARAM_FINAL_JOKER_COUNTER)
                        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, -1, 0, 0, MOVE_TIMESPAN);
                    }
                    else
                    {
                        event_add_pop_joker(j_idx, SCORE_TIMESPAN);
                        event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_FILTER, "Safe!", SCORE_TIMESPAN);
                    }
                }
                break;
            }
            case JOKER_TYPE_POPCORN:
            {
                int param = g_game_state.jokers.jokers[j_idx].param1;
                if (round_won && param > 0)
                {
                    game_util_set_joker_param(j_idx, param - 1);
                    if (param - 1 == 0)
                    {
                        event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_RED, "Eaten!", SCORE_TIMESPAN);
                        game_remove_joker(j_idx);
                        AUTO_EVENT_DEC(SCORE_PARAM_FINAL_JOKER_COUNTER)
                        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, -1, 0, 0, MOVE_TIMESPAN);
                    }
                    else
                    {
                        event_add_shake_joker(j_idx, SCORE_TIMESPAN);
                        event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_RED, "-4 Mult", SCORE_TIMESPAN);
                    }
                }
                break;
            }
            case JOKER_TYPE_EGG:
            {
                if (round_won)
                {
                    joker_egg_end_of_round(&g_game_state.jokers.jokers[j_idx]);
                    event_add_pop_joker(j_idx, SCORE_TIMESPAN);
                    event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_MONEY, "Value Up!", SCORE_TIMESPAN);
                }
                break;
            }
            case JOKER_TYPE_GIFT_CARD:
            {
                if (round_won)
                {
                    joker_gift_card_end_of_round(&g_game_state.jokers, &g_game_state.consumables);
                    event_add_pop_joker(j_idx, SCORE_TIMESPAN);
                    event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_MONEY, "Value Up!", SCORE_TIMESPAN);
                }
                break;
            }
            case JOKER_TYPE_TURTLE_BEAN:
            {
                if (round_won)
                {
                    if (joker_turtle_bean_end_of_round(&g_game_state.jokers.jokers[j_idx]))
                    {
                        event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_FILTER, "Eaten!", SCORE_TIMESPAN);
                        game_remove_joker(j_idx);
                        AUTO_EVENT_DEC(SCORE_PARAM_FINAL_JOKER_COUNTER)
                        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, -1, 0, 0, MOVE_TIMESPAN);
                    }
                    else
                    {
                        event_add_shake_joker(j_idx, SCORE_TIMESPAN);
                        event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_FILTER, "-1 Hand Size", SCORE_TIMESPAN);
                    }
                }
                break;
            }
            case JOKER_TYPE_ANCIENT_JOKER:
            {
                // 1.0.1f: the suit can no longer repeat between rounds
                int old_suit = game_util_get_joker_param(j_idx);
                int new_suit = game_util_rand(0, 2);
                if (new_suit >= old_suit) new_suit++;
                game_util_set_joker_param(j_idx, new_suit);
                event_add_pop_joker(j_idx, SCORE_TIMESPAN);
                break;
            }
            case JOKER_TYPE_TO_DO_LIST:
            {
                // 1.0.1f: the poker hand always changes at the end of the round
                int old_hand = game_util_get_joker_param(j_idx);
                int new_hand = game_util_get_random_poker_hand();
                for (int tries = 0; new_hand == old_hand && tries < 50; tries++)
                    new_hand = game_util_get_random_poker_hand();
                game_util_set_joker_param(j_idx, new_hand);
                event_add_pop_joker(j_idx, SCORE_TIMESPAN);
                break;
            }
            case JOKER_TYPE_INVISIBLE_JOKER:
            {
                if (round_won)
                {
                    bool active = joker_invisible_end_of_round(&g_game_state.jokers.jokers[j_idx]);
                    char msg[24];
                    if (active) snprintf(msg, sizeof(msg), "Active!");
                    else snprintf(msg, sizeof(msg), "%d/%d", g_game_state.jokers.jokers[j_idx].param1, INVISIBLE_JOKER_ROUNDS);
                    event_add_pop_joker(j_idx, SCORE_TIMESPAN);
                    event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_FILTER, msg, SCORE_TIMESPAN);
                }
                break;
            }
            case JOKER_TYPE_MAIL_IN_REBATE:
            {
                game_util_set_joker_param(j_idx, joker_mail_in_rebate_pick_rank(&g_game_state.full_deck));
                event_add_pop_joker(j_idx, SCORE_TIMESPAN);
                break;
            }
            case JOKER_TYPE_CAMPFIRE:
            case JOKER_TYPE_HIT_THE_ROAD:
            {
                if (round_won && joker_on_round_won(&g_game_state.jokers.jokers[j_idx], g_game_state.blind > GAME_BLIND_LARGE))
                {
                    event_add_pop_joker(j_idx, SCORE_TIMESPAN);
                    event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_RED, "Reset", SCORE_TIMESPAN);
                }
                break;
            }
            case JOKER_TYPE_CASTLE:
            {
                g_game_state.jokers.jokers[j_idx].param2 = joker_castle_pick_suit(&g_game_state.full_deck);
                event_add_pop_joker(j_idx, SCORE_TIMESPAN);
                break;
            }
            case JOKER_TYPE_ROCKET:
            {
                // "Gains $2 per Boss Blind defeated" — only on the win path
                if (g_game_state.blind > GAME_BLIND_LARGE && round_won)
                {
                    game_util_set_joker_param(j_idx, g_game_state.jokers.jokers[j_idx].param1 + 2);
                    event_add_pop_joker(j_idx, SCORE_TIMESPAN);
                    event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_MONEY, "Upgrade!", SCORE_TIMESPAN);
                }
                break;
            }
            default:
                break;
        }
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_END_ROUND_NEXT_JOKER) // Go to next Joker
    {
        g_automated_event->params[SCORE_PARAM_FINAL_JOKER_COUNTER]++;
        AUTO_EVENT_GO_TO_STAGE(SCORE_END_ROUND_JOKERS)
    }

    AUTO_EVENT_NAMED_STAGE(END_ROUND)
    {
        bool round_won = (g_game_state.score >= game_get_current_blind_score()) ||
                         (AUTO_EVENT_VAL(SCORE_PARAM_MR_BONES_SAVED) != 0);
        if (round_won)
        {
            g_game_state.stats.unused_discards_total += g_game_state.current_discards;
            stake_end_of_round_jokers(&g_game_state);
            if (g_game_state.blind > GAME_BLIND_LARGE)
            {
                deck_on_boss_defeat(&g_game_state);
            }
        }
        tag_on_round_end(&g_game_state);
        blind_on_defeat(&g_game_state);
        game_util_copy_deck(&g_game_state.full_deck, &g_game_state.current_deck);
        game_util_shuffle_deck(&g_game_state.current_deck);
        g_game_state.stats.max_score = MAX(g_game_state.stats.max_score, g_game_state.score);
        if (round_won)
        {
            if (stake_is_win_round(&g_game_state))
            {
                game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON_END);
            }
            else
            {
                game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON);
                AUTO_EVENT_EXIT_AND_CALL(AUTOMATED_EVENT_CASH_OUT, 0, 0)
            }
        }
        else if (g_game_state.current_hands == 0)
        {
            g_game_state.stats.max_score = MAX(g_game_state.stats.max_score, g_game_state.score);
            game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_LOST_END);
        }
    }

    AUTO_EVENT_END()

    return true;
}

int get_first_selected_card()
{
    for (int i = 0; i < g_game_state.hand.card_count; i++)
    {
        if (g_game_state.hand.cards[i]->selected) return i;
    }

    return -1;
}

#define DISCARD_TIMESPAN    10
#define DISCARD_PARAM_JOKER_COUNTER 0
#define DISCARD_PARAM_DESTROY_SINGLE 1

bool automated_event_discard()
{
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE()
    {
        AUTO_EVENT_SET_VAL(DISCARD_PARAM_JOKER_COUNTER, 0)
        AUTO_EVENT_SET_VAL(DISCARD_PARAM_DESTROY_SINGLE, 0)
    }

    AUTO_EVENT_NAMED_STAGE(DISCARD_JOKERS) // Discard jokers
    {
        if (AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER) == g_game_state.jokers.joker_count)
        {
            AUTO_EVENT_GO_TO_STAGE(DISCARD)
        }

        int j_idx = AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER);
        int discards_before = g_game_state.discards_used_in_round - 1;

        switch (game_util_get_joker_type(j_idx))
        {
            case JOKER_TYPE_FACELESS_JOKER:
            {
                int face_count = 0;
                for(int i = 0; i < g_game_state.hand.card_count; i++)
                {
                    if (g_game_state.hand.cards[i]->selected && game_util_is_card_face(g_game_state.hand.cards[i]))
                    {
                        face_count++;
                        if (face_count == 3)
                        {
                            AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 0, 5, j_idx, EVENT_CARD_LOCATION_JOKER, -1)
                            break;
                        }
                    }
                }
                break;
            }
            case JOKER_TYPE_BURNT_JOKER:
            {
                if (joker_burnt_joker_triggers(discards_before, false))
                {
                    struct Card *cards[5];
                    int sel_count = 0;
                    for (int i = 0; i < g_game_state.hand.card_count && sel_count < 5; i++)
                    {
                        if (g_game_state.hand.cards[i]->selected) cards[sel_count++] = g_game_state.hand.cards[i];
                    }
                    int scoring_cards[5];
                    int scoring_count = 0;
                    int hand_type = game_get_selected_poker_hand(cards, sel_count, scoring_cards, &scoring_count);
                    if (hand_type > GAME_POKER_HAND_NONE)
                    {
                        game_level_up_poker_hand(hand_type);
                        event_add_pop_joker(j_idx, VARIABLE_TIME(30));
                        event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_FILTER, "Upgrade!", VARIABLE_TIME(SCORE_TIMESPAN));
                        AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                    }
                }
                break;
            }
            default:
                break;
        }

        switch (game_util_get_real_joker_type(j_idx))
        {
            case JOKER_TYPE_GREEN_JOKER:
            {
                int param = g_game_state.jokers.jokers[j_idx].param1;
                if (param > 0)
                {
                    game_util_set_joker_param(j_idx, param - 1);
                    event_add_shake_joker(j_idx, 30);
                    event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_RED, "-1 Mult", 30);
                }
                break;
            }
            case JOKER_TYPE_RAMEN:
            {
                if (joker_ramen_on_discard(&g_game_state.jokers.jokers[j_idx], g_game_state.selected_cards_count))
                {
                    event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_FILTER, "Eaten!", 30);
                    game_remove_joker(j_idx);
                    AUTO_EVENT_DEC(DISCARD_PARAM_JOKER_COUNTER)
                    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, -1, 0, 0, MOVE_TIMESPAN);
                }
                else
                {
                    event_add_shake_joker(j_idx, 30);
                    char msg[24];
                    snprintf(msg, sizeof(msg), "-X%g Mult", (double)g_game_state.selected_cards_count * 0.01);
                    event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_RED, msg, 30);
                }
                break;
            }
            case JOKER_TYPE_TRADING_CARD:
            {
                if (joker_trading_card_triggers(discards_before, g_game_state.selected_cards_count, false))
                {
                    AUTO_EVENT_SET_VAL(DISCARD_PARAM_DESTROY_SINGLE, 1)
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 0, 3, j_idx, EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            default:
                break;
        }
    }

    AUTO_EVENT_NAMED_STAGE() // Go to next Joker
    {
        AUTO_EVENT_INC(DISCARD_PARAM_JOKER_COUNTER)
        AUTO_EVENT_GO_TO_STAGE(DISCARD_JOKERS)
    }

    AUTO_EVENT_NAMED_STAGE(DISCARD)
    {
        g_automated_event->params[0] = get_first_selected_card();
        if (g_automated_event->params[0] < 0)
        {
            int cards_to_draw = blind_draw_count(&g_game_state, game_util_get_hand_size());
            g_game_state.selected_cards_count = 0;
            g_game_state.highlighted_item = 0;
            if (cards_to_draw > 0)
            {
                automated_event_set(AUTOMATED_EVENT_DRAW, 1, cards_to_draw);
                g_automated_event->frame_count = -1;
                return true;
            }
            else
            {
                blind_on_drawn_to_hand(&g_game_state);
                event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, 0, 0, 0, DISCARD_TIMESPAN);
                AUTO_EVENT_GO_TO_END()
            }
        }
        struct Card *card = g_game_state.hand.cards[g_automated_event->params[0]];
        event_add(EVENT_MOVE_CARD, 0, EVENT_CARD_LOCATION_HAND, g_automated_event->params[0], SCREEN_WIDTH + 10, card->draw.y, DISCARD_TIMESPAN);
    }

    AUTO_EVENT_STAGE_WAIT(DISCARD_TIMESPAN)

    AUTO_EVENT_STAGE()
    {
        // Purple seal: always creates a Tarot when discarded and there is room (card.lua:2202)
        struct Card *discarded = g_game_state.hand.cards[g_automated_event->params[0]];
        if (!discarded->debuffed &&
            discarded->seal == CARD_SEAL_PURPLE &&
            game_util_has_room_in_consumables())
        {
            // the card already left the screen: anchor to the consumables like the hook-discard path
            event_add_show_text(0, EVENT_CARD_LOCATION_CONSUMABLES, SCORE_NUMBER_TEXT_TAROT, "+1 Tarot", 30);
            game_add_random_tarot_consumable();
        }

        notify_card_discarded(discarded);
        discarded->selected = false;
        discarded->face_down = false;
        discarded->forced_selection = false;
        game_discard_card(g_automated_event->params[0]);
        if (AUTO_EVENT_VAL(DISCARD_PARAM_DESTROY_SINGLE))
        {
            game_remove_card_from_full_deck(discarded);
            AUTO_EVENT_SET_VAL(DISCARD_PARAM_DESTROY_SINGLE, 0)
        }
        AUTO_EVENT_GO_TO_STAGE(DISCARD)
    }

    AUTO_EVENT_END()

    return true;
}

#define CARD_SWAP_TIMESPAN  7

// params 0 -> 1st card/joker to be swapped
// params 1 -> 2nd card/joker to be swapped
// params 2 -> card joker location

bool automated_event_hand_card_swap()
{
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE()
    {
        switch(g_automated_event->params[2])
        {
            case EVENT_CARD_LOCATION_HAND:
            {
                struct Card *temp_card = g_game_state.hand.cards[g_automated_event->params[1]];
                g_game_state.hand.cards[g_automated_event->params[1]] = g_game_state.hand.cards[g_automated_event->params[0]];
                g_game_state.hand.cards[g_automated_event->params[0]] = temp_card;
                break;
            }
            case EVENT_CARD_LOCATION_JOKER:
            {
                struct Joker temp_joker = g_game_state.jokers.jokers[g_automated_event->params[1]];
                g_game_state.jokers.jokers[g_automated_event->params[1]] = g_game_state.jokers.jokers[g_automated_event->params[0]];
                g_game_state.jokers.jokers[g_automated_event->params[0]] = temp_joker;
                break;
            }
            case EVENT_CARD_LOCATION_CONSUMABLES:
            {
                struct ConsumableItem temp_item = g_game_state.consumables.items[g_automated_event->params[1]];
                g_game_state.consumables.items[g_automated_event->params[1]] = g_game_state.consumables.items[g_automated_event->params[0]];
                g_game_state.consumables.items[g_automated_event->params[0]] = temp_item;
                break;
            }
        }
        g_game_state.highlighted_item = g_automated_event->params[1];
        event_add(EVENT_ARRANGE_CARDS, 0, g_automated_event->params[2], 0, 0, 0, CARD_SWAP_TIMESPAN);
    }
    AUTO_EVENT_STAGE_WAIT(CARD_SWAP_TIMESPAN)

    AUTO_EVENT_END()

    return true;
}

#define DRAW_TIMESPAN    7

// params 0 -> number of cards to draw

bool automated_event_draw_cards()
{
    AUTO_EVENT_START()

    AUTO_EVENT_NAMED_STAGE(DRAW_CARD)
    {
        if (g_automated_event->params[0] <= 0 || g_game_state.current_deck.card_count == 0)
        {
            AUTO_EVENT_GO_TO_STAGE(AFTER_DRAW)
        }
        game_draw_card_into_hand();
        game_sort_hand();
        g_automated_event->params[0]--;

        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, 0, 0, 0, DRAW_TIMESPAN);
    }

    AUTO_EVENT_STAGE_WAIT(DRAW_TIMESPAN)

    AUTO_EVENT_STAGE()
    {
        if (g_automated_event->params[0] > 0 && g_game_state.current_deck.card_count > 0)
        {
            AUTO_EVENT_GO_TO_STAGE(DRAW_CARD)
        }
    }

    AUTO_EVENT_NAMED_STAGE(AFTER_DRAW)
    {
        if (g_game_state.stage == GAME_STAGE_INGAME)
        {
            if (!g_game_state.first_hand_drawn)
            {
                g_game_state.first_hand_drawn = true;
                bool smeared = game_util_has_joker_type(JOKER_TYPE_SMEARED_JOKER);
                bool pareidolia = game_util_has_joker_type(JOKER_TYPE_PAREIDOLIA);
                bool cert_added = false;
                for (int i = 0; i < g_game_state.jokers.joker_count; i++)
                {
                    if (game_util_get_joker_type(i) == JOKER_TYPE_CERTIFICATE)
                    {
                        if (joker_certificate_create_card(&g_game_state))
                        {
                            struct Card *nc = g_game_state.hand.cards[g_game_state.hand.card_count - 1];
                            game_init_draw_object(&nc->draw);
                            nc->draw.x = nc->draw.initial_x = g_game_state.jokers.jokers[i].draw.x;
                            nc->draw.y = nc->draw.initial_y = g_game_state.jokers.jokers[i].draw.y;
                            blind_debuff_card(&g_game_state, nc, smeared, pareidolia);
                            event_add_pop_joker(i, 20);
                            cert_added = true;
                        }
                    }
                }
                if (cert_added)
                {
                    game_sort_hand();
                    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, 0, 0, 0, DRAW_TIMESPAN);
                }
            }

            blind_on_drawn_to_hand(&g_game_state);

            // If Cerulean Bell auto-selected a forced card, update the preview & card lift
            if (g_game_state.selected_cards_count > 0)
            {
                struct Card *cards[5];
                int sel = 0;
                for (int i = 0; i < g_game_state.hand.card_count && sel < 5; i++)
                {
                    if (g_game_state.hand.cards[i]->selected) cards[sel++] = g_game_state.hand.cards[i];
                }
                int scoring_cards[5];
                int scoring_count = 0;
                g_game_state.current_poker_hand = game_get_selected_poker_hand(cards, sel, scoring_cards, &scoring_count);
                if (g_game_state.current_poker_hand > GAME_POKER_HAND_NONE)
                {
                    g_game_state.current_base_chips = g_game_state.poker_hand_base_chips[g_game_state.current_poker_hand];
                    g_game_state.current_base_mult = g_game_state.poker_hand_base_mult[g_game_state.current_poker_hand];
                }
                game_set_card_hand_positions();
            }
        }
    }

    AUTO_EVENT_END()

    return true;
}

#define CASHOUT_LINE_TIMESPAN   20

#define CASHOUT_PARAM_JOKER_COUNTER   0

bool automated_event_cash_out()
{
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE() // Rise cash out window
    {
        event_add_interpolate_value(&g_game_state.cash_out_panel_y, SCREEN_HEIGHT, 100.0f, 20);
    }

    AUTO_EVENT_STAGE_WAIT(20)

    AUTO_EVENT_STAGE() // Blind money
    {
        struct BlindType *blind_type = &g_game_state.current_blinds[g_game_state.blind];
        g_game_state.cash_out_blind = (g_game_state.blind == GAME_BLIND_SMALL)
            ? stake_small_blind_reward(g_game_state.selected_stake)
            : blind_type->cash_out_blind;
        g_game_state.cash_out_blind = challenge_blind_reward(challenge_active(), g_game_state.blind, g_game_state.cash_out_blind);
        g_game_state.cash_out_value += g_game_state.cash_out_blind;

        // Investment Tag: +$25 after defeating the Boss Blind
        int inv_bonus = tag_on_boss_defeat_cashout(&g_game_state, g_game_state.blind > GAME_BLIND_LARGE);
        g_game_state.cash_out_tags = inv_bonus;
        g_game_state.cash_out_jokers += inv_bonus;
        g_game_state.cash_out_value += inv_bonus;
        audio_play_sfx(SFX_COIN1, 1.0f);
    }

    AUTO_EVENT_STAGE_WAIT(CASHOUT_LINE_TIMESPAN)

    AUTO_EVENT_STAGE() // Remaining hands (& discards on Green Deck)
    {
        g_game_state.cash_out_hands = g_game_state.current_hands * deck_money_per_hand(&g_game_state);
        g_game_state.cash_out_discards = g_game_state.current_discards * deck_money_per_discard(&g_game_state);
        g_game_state.cash_out_value += g_game_state.cash_out_hands + g_game_state.cash_out_discards;
        audio_play_sfx(SFX_COIN1, 1.0f);
    }

    AUTO_EVENT_STAGE_WAIT(CASHOUT_LINE_TIMESPAN)

    AUTO_EVENT_STAGE() // Interest money
    {
        if (deck_has_interest(&g_game_state))
        {
            int interest_amount = cashout_to_the_moon_rate(game_util_get_real_joker_type_count(JOKER_TYPE_TO_THE_MOON));
            g_game_state.cash_out_interest = cashout_interest(g_game_state.wealth, interest_amount, voucher_interest_cap(&g_game_state));
            g_game_state.cash_out_value += g_game_state.cash_out_interest;
        }
        else
        {
            g_game_state.cash_out_interest = 0;
        }

        audio_play_sfx(SFX_COIN1, 1.0f);
        AUTO_EVENT_SET_VAL(CASHOUT_PARAM_JOKER_COUNTER, 0)
    }

    AUTO_EVENT_STAGE_WAIT(CASHOUT_LINE_TIMESPAN)

    AUTO_EVENT_NAMED_STAGE(CASHOUT_JOKERS) // Cashout jokers
    {
        if (AUTO_EVENT_VAL(CASHOUT_PARAM_JOKER_COUNTER) == g_game_state.jokers.joker_count)
        {
            AUTO_EVENT_GO_TO_STAGE(END_ROUND)
        }

        switch (game_util_get_joker_type(AUTO_EVENT_VAL(CASHOUT_PARAM_JOKER_COUNTER)))
        {
            case JOKER_TYPE_DELAYED_GRAT:
            {
                // Vanilla: $2 per REMAINING discard, only if none used
                int delta = cashout_delayed_grat(g_game_state.current_discards, g_game_state.discards_used_in_round, 2);
                if (delta > 0)
                {
                    g_game_state.cash_out_jokers += delta;
                    g_game_state.cash_out_value += delta;
                    event_add_pop_joker(AUTO_EVENT_VAL(CASHOUT_PARAM_JOKER_COUNTER), 30);
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, 30)
                }
                break;
            }
            case JOKER_TYPE_ROCKET:
            {
                int delta = cashout_rocket(game_util_get_joker_param(AUTO_EVENT_VAL(CASHOUT_PARAM_JOKER_COUNTER)));
                g_game_state.cash_out_jokers += delta;
                g_game_state.cash_out_value += delta;
                event_add_pop_joker(AUTO_EVENT_VAL(CASHOUT_PARAM_JOKER_COUNTER), 30);
                AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, 30)
                break;
            }
            // (JOKER_TYPE_TO_THE_MOON is paid through the interest row:
            //  each copy raises the interest rate by $1, like vanilla)
            case JOKER_TYPE_GOLDEN_JOKER:
            {
                int delta = cashout_golden_joker();
                g_game_state.cash_out_jokers += delta;
                g_game_state.cash_out_value += delta;
                event_add_pop_joker(AUTO_EVENT_VAL(CASHOUT_PARAM_JOKER_COUNTER), 30);
                AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, 30)
                break;
            }
            default:
                break;
        }
    }

    AUTO_EVENT_NAMED_STAGE() // Go to next Joker
    {
        AUTO_EVENT_INC(CASHOUT_PARAM_JOKER_COUNTER)
        AUTO_EVENT_GO_TO_STAGE(CASHOUT_JOKERS)
    }

    AUTO_EVENT_NAMED_STAGE(END_ROUND)
    {
        g_game_state.cash_out_done = true;
    }

    AUTO_EVENT_END()

    return true;
}

bool automated_event_sort_hand()
{
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE()
    {
        game_sort_hand();
        game_set_card_hand_initial_positions();
        game_set_card_hand_final_positions();

        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, 0, 0, 0, 10);
    }

    AUTO_EVENT_STAGE_WAIT(10)

    AUTO_EVENT_END()

    return true;
}

bool automated_event_buy_joker()
{
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE()
    {
        AUTO_EVENT_SET_VAL(0, g_game_state.input_focused_zone)

        g_game_state.input_focused_zone = -1;

        if (AUTO_EVENT_VAL(0) == INPUT_FOCUSED_ZONE_SHOP_SINGLES)
        {
            game_add_joker(&(g_game_state.shop.items[g_game_state.highlighted_item].info.joker));
            g_game_state.shop.items[g_game_state.highlighted_item].available = false;
            g_game_state.shop.item_count--;
        }
        else if (AUTO_EVENT_VAL(0) == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS)
        {
            game_add_joker(&(g_game_state.shop.booster_items[g_game_state.highlighted_item].info.joker));
            g_game_state.shop.booster_items[g_game_state.highlighted_item].available = false;
            g_game_state.shop.booster_item_count--;
        }

        g_game_state.stats.cards_purchased++;

        game_set_initial_final_joker_position();

        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, 0, 0, 0, 10);
    }

    AUTO_EVENT_STAGE_WAIT(10)

    AUTO_EVENT_STAGE()
    {
        if (AUTO_EVENT_VAL(0) == INPUT_FOCUSED_ZONE_SHOP_SINGLES)
        {
            if (g_game_state.shop.item_count > 0)
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;
                g_game_state.highlighted_item = game_util_get_first_shop_single_index();
            }
            else
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
            }
        }
        else if (AUTO_EVENT_VAL(0) == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS)
        {
            // Check if all items picked
            if (g_game_state.shop.booster_total_items - g_game_state.shop.booster_item_count == (g_game_state.shop.opened_booster.size == BOOSTER_PACK_SIZE_MEGA ? 2 : 1))
            {
                game_finish_booster_pack();
            }
            else
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
                g_game_state.highlighted_item = game_util_get_first_shop_booster_item_index();
            }
        }
    }

    AUTO_EVENT_END()

    return true;
}

bool automated_event_buy_consumable()
{
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE()
    {
        g_game_state.input_focused_zone = -1;

        g_game_state.consumables.items[g_game_state.consumables.item_count].type = g_game_state.shop.items[g_game_state.highlighted_item].type;
        g_game_state.consumables.items[g_game_state.consumables.item_count].planet = g_game_state.shop.items[g_game_state.highlighted_item].info.planet;
        g_game_state.consumables.items[g_game_state.consumables.item_count].tarot = g_game_state.shop.items[g_game_state.highlighted_item].info.tarot;
        g_game_state.consumables.items[g_game_state.consumables.item_count].spectral = g_game_state.shop.items[g_game_state.highlighted_item].info.spectral;
        g_game_state.consumables.item_count++;
        g_game_state.shop.items[g_game_state.highlighted_item].available = false;
        g_game_state.shop.item_count--;

        g_game_state.stats.cards_purchased++;

        game_set_initial_final_consumable_position();

        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
    }

    AUTO_EVENT_STAGE_WAIT(10)

    AUTO_EVENT_STAGE()
    {
        if (g_game_state.shop.item_count > 0)
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;
            g_game_state.highlighted_item = game_util_get_first_shop_single_index();
        }
        else
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
        }
    }

    AUTO_EVENT_END()

    return true;
}

bool automated_event_sell_joker()
{
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE()
    {
        g_game_state.input_focused_zone = -1;

        int sold_idx = g_game_state.highlighted_item;
        int sold_type = g_game_state.jokers.jokers[sold_idx].type;
        bool sold_debuffed = g_game_state.jokers.jokers[sold_idx].debuffed;

        g_game_state.wealth += game_util_get_joker_sell_price(&(g_game_state.jokers.jokers[sold_idx]));

        bool should_disable_boss = false;
        if (!sold_debuffed && sold_type == JOKER_TYPE_LUCHADOR &&
            joker_luchador_should_disable_boss(g_game_state.stage, blind_current_is_boss(&g_game_state), g_game_state.blind_state.disabled))
        {
            event_add_show_text_joker(sold_idx, SCORE_NUMBER_TEXT_FILTER, "Boss Disabled!", 30);
            should_disable_boss = true;
        }
        if (!sold_debuffed && sold_type == JOKER_TYPE_DIET_COLA)
        {
            joker_diet_cola_on_sell(&g_game_state);
        }
        if (!sold_debuffed && sold_type == JOKER_TYPE_INVISIBLE_JOKER)
        {
            int max_slots = g_game_state.joker_slots + g_game_state.jokers.negative_count;
            if (joker_invisible_on_sell(&g_game_state.jokers, sold_idx, max_slots))
            {
                event_add_show_text_joker(sold_idx, SCORE_NUMBER_TEXT_FILTER, "Duplicated!", 30);
            }
        }
        // Verdant Leaf: all cards debuffed until 1 Joker sold
        if (g_game_state.stage == GAME_STAGE_INGAME &&
            !g_game_state.blind_state.disabled &&
            blind_current_type(&g_game_state) == GAME_BLIND_VERDANT_LEAF)
        {
            should_disable_boss = true;
        }

        game_remove_joker(sold_idx);
        notify_card_sold();

        if (should_disable_boss)
        {
            bool was_manacle = g_game_state.blind_state.manacle_active;
            blind_disable(&g_game_state,
                          game_util_has_joker_type(JOKER_TYPE_SMEARED_JOKER),
                          game_util_has_joker_type(JOKER_TYPE_PAREIDOLIA));
            if (was_manacle && g_game_state.current_deck.card_count > 0)
            {
                game_draw_card_into_hand();
                game_sort_hand();
                event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, 0, 0, 0, 10);
            }
        }
        else if (g_game_state.stage == GAME_STAGE_INGAME &&
                 (sold_type == JOKER_TYPE_SMEARED_JOKER || sold_type == JOKER_TYPE_PAREIDOLIA))
        {
            blind_refresh_all_debuffs(&g_game_state,
                                      game_util_has_joker_type(JOKER_TYPE_SMEARED_JOKER),
                                      game_util_has_joker_type(JOKER_TYPE_PAREIDOLIA));
        }

        g_game_state.highlighted_item--;
        if (g_game_state.highlighted_item < 0) g_game_state.highlighted_item = 0;

        game_set_initial_final_joker_position();

        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, 0, 0, 0, 10);
    }

    AUTO_EVENT_STAGE_WAIT(10)

    AUTO_EVENT_STAGE()
    {
        // Disabling The Wall / Violet Vessel mid-round can immediately beat the blind
        if (g_game_state.stage == GAME_STAGE_INGAME &&
            g_game_state.sub_stage == GAME_SUBSTAGE_INGAME_PICK_HAND &&
            g_game_state.score >= game_get_current_blind_score())
        {
            g_game_state.stats.unused_discards_total += g_game_state.current_discards;
            stake_end_of_round_jokers(&g_game_state);
            if (g_game_state.blind > GAME_BLIND_LARGE)
            {
                deck_on_boss_defeat(&g_game_state);
            }
            tag_on_round_end(&g_game_state);
            blind_on_defeat(&g_game_state);
            if (stake_is_win_round(&g_game_state))
            {
                game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON_END);
            }
            else
            {
                game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON);
                AUTO_EVENT_EXIT_AND_CALL(AUTOMATED_EVENT_CASH_OUT, 0, 0)
            }
        }

        if (g_game_state.jokers.joker_count > 0)
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_JOKERS;
        }
        else
        {
            g_game_state.input_focused_zone = game_util_get_default_focus_zone();
        }
    }

    AUTO_EVENT_END()

    return true;
}

bool automated_event_sell_consumable()
{
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE()
    {
        g_game_state.input_focused_zone = -1;

        switch (g_game_state.consumables.items[g_game_state.highlighted_item].type)
        {
            case ITEM_TYPE_PLANET:
            {
                g_game_state.wealth += game_util_get_planet_sell_price(&(g_game_state.consumables.items[g_game_state.highlighted_item].planet));
                break;
            }
            case ITEM_TYPE_TAROT:
            {
                g_game_state.wealth += game_util_get_tarot_sell_price(&(g_game_state.consumables.items[g_game_state.highlighted_item].tarot));
                break;
            }
            case ITEM_TYPE_SPECTRAL:
            {
                g_game_state.wealth += game_util_get_spectral_sell_price(&(g_game_state.consumables.items[g_game_state.highlighted_item].spectral));
                break;
            }
            default:
                break;
        }

        for(int j = g_game_state.highlighted_item+1; j < g_game_state.consumables.item_count; j++)
        {
            g_game_state.consumables.items[j - 1] = g_game_state.consumables.items[j];
        }
        g_game_state.consumables.item_count--;
        notify_card_sold();

        g_game_state.highlighted_item--;
        if (g_game_state.highlighted_item < 0) g_game_state.highlighted_item = 0;

        game_set_initial_final_consumable_position();

        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
    }

    AUTO_EVENT_STAGE_WAIT(10)

    AUTO_EVENT_STAGE()
    {
        if (g_game_state.consumables.item_count > 0)
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
        }
        else
        {
            g_game_state.input_focused_zone = game_util_get_default_focus_zone();
        }
    }

    AUTO_EVENT_END()

    return true;
}

bool automated_event_use_planet()
{
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE()
    {
        g_automated_event->params[0] = g_game_state.input_focused_zone;

        g_game_state.input_focused_zone = -1;

        switch(g_automated_event->params[0])
        {
            case INPUT_FOCUSED_ZONE_CONSUMABLES:
            {
                g_automated_event->planet = &g_game_state.consumables.items[g_game_state.highlighted_item].planet;
                break;
            }
            case INPUT_FOCUSED_ZONE_SHOP_SINGLES:
            {
                g_automated_event->planet = &g_game_state.shop.items[g_game_state.highlighted_item].info.planet;
                break;
            }
            case INPUT_FOCUSED_ZONE_BOOSTER_ITEMS:
            {
                g_automated_event->planet = &g_game_state.shop.booster_items[g_game_state.highlighted_item].info.planet;
                break;
            }
            default:
            {
                break;
            }
        }

        event_add_shake_item(&g_automated_event->planet->draw, 30);

        struct PlanetType *planet_type = &(g_planet_types[g_automated_event->planet->type]);
        int poker_hand = planet_type->poker_hand;
        g_game_state.current_poker_hand = poker_hand;
        g_game_state.current_base_chips = g_game_state.poker_hand_base_chips[poker_hand];
        g_game_state.current_base_mult = g_game_state.poker_hand_base_mult[poker_hand];

        g_game_state.last_used_consumable_item_type = ITEM_TYPE_PLANET;
        g_game_state.last_used_consumable_tarot_planet_type = g_automated_event->planet->type;
    }

    AUTO_EVENT_STAGE_WAIT(20)

    AUTO_EVENT_STAGE()
    {
        event_add_interpolate_value(&(g_automated_event->planet->draw.white_factor), 0.0f, 1.0f, 40);

        struct PlanetType *planet_type = &(g_planet_types[g_automated_event->planet->type]);
        int poker_hand = planet_type->poker_hand;
        g_game_state.poker_hand_base_chips[poker_hand] += planet_type->chips;
        g_game_state.poker_hand_base_mult[poker_hand] += planet_type->mult;
        g_game_state.poker_hand_level[poker_hand]++;

        g_game_state.current_poker_hand = poker_hand;
        g_game_state.current_base_chips = g_game_state.poker_hand_base_chips[poker_hand];
        g_game_state.current_base_mult = g_game_state.poker_hand_base_mult[poker_hand];

        for (int i = 0; i < g_game_state.jokers.joker_count; i++)
        {
            if (joker_on_planet_used(&g_game_state.jokers.jokers[i]))
            {
                char msg[24];
                snprintf(msg, sizeof(msg), "X%g Mult", (double)g_game_state.jokers.jokers[i].param1 / 100.0);
                event_add_pop_joker(i, 30);
                event_add_show_text_joker(i, SCORE_NUMBER_TEXT_RED, msg, 30);
            }
        }
    }

    AUTO_EVENT_STAGE_WAIT(41)

    AUTO_EVENT_STAGE()
    {
        g_game_state.current_poker_hand = GAME_POKER_HAND_NONE;
        g_game_state.current_base_chips = 0;
        g_game_state.current_base_mult = 0;

        switch(g_automated_event->params[0])
        {
            case INPUT_FOCUSED_ZONE_CONSUMABLES:
            {
                for(int j = g_game_state.highlighted_item+1; j < g_game_state.consumables.item_count; j++)
                {
                    g_game_state.consumables.items[j - 1] = g_game_state.consumables.items[j];
                }
                g_game_state.consumables.item_count--;

                g_game_state.highlighted_item--;
                if (g_game_state.highlighted_item < 0) g_game_state.highlighted_item = 0;

                game_set_initial_final_consumable_position();

                event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
                break;
            }
            case INPUT_FOCUSED_ZONE_SHOP_SINGLES:
            {
                g_game_state.shop.items[g_game_state.highlighted_item].available = false;
                g_game_state.shop.item_count--;
                break;
            }
            case INPUT_FOCUSED_ZONE_BOOSTER_ITEMS:
            {
                g_game_state.shop.booster_items[g_game_state.highlighted_item].available = false;
                g_game_state.shop.booster_item_count--;
                break;
            }
            default:
            {
                break;
            }
        }
    }

    AUTO_EVENT_STAGE_WAIT(10)

    AUTO_EVENT_STAGE()
    {
        if (g_automated_event->params[0] == INPUT_FOCUSED_ZONE_CONSUMABLES && g_game_state.consumables.item_count > 0)
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
        }
        else if (g_automated_event->params[0] == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS)
        {
            // Check if all items picked
            if (g_game_state.shop.booster_total_items - g_game_state.shop.booster_item_count == (g_game_state.shop.opened_booster.size == BOOSTER_PACK_SIZE_MEGA ? 2 : 1))
            {
                game_finish_booster_pack();
            }
            else
            {
                g_game_state.highlighted_item = game_util_get_first_shop_booster_item_index();
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
            }
        }
        else
        {
            g_game_state.input_focused_zone = game_util_get_default_focus_zone();
        }
    }

    AUTO_EVENT_END()

    return true;
}

#define USE_TAROT_CREATE_CONSUMABLES 1

#define USE_TAROT_CREATE_CONSUMABLES_VALUE_LAST     1
#define USE_TAROT_CREATE_CONSUMABLES_VALUE_TAROTS   2
#define USE_TAROT_CREATE_CONSUMABLES_VALUE_PLANETS  3

// Spectral effects: state change in core/spectral.c, presentation here
static void automated_event_apply_spectral(int type)
{
    struct SpectralResult res;
    spectral_use(&g_game_state, type, &res);

    game_notify_cards_added(res.created_count);
    for (int i = 0; i < res.destroyed_count; i++) game_notify_card_destroyed(res.destroyed[i]);
    for (int i = 0; i < res.created_count; i++)
    {
        // enter from the deck, like a drawn card
        game_init_draw_object(&(res.created[i]->draw));
        res.created[i]->draw.x = res.created[i]->draw.initial_x = 400;
        res.created[i]->draw.y = res.created[i]->draw.initial_y = 200;
    }
    for (int i = 0; i < g_game_state.hand.card_count; i++)
    {
        event_add_shake_item(&(g_game_state.hand.cards[i]->draw), 20);
    }
    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, -1, 0, 0, 20);

    if (res.create_joker_rarity >= 0)
    {
        int joker_types[MAX_JOKERS];
        for (int i = 0; i < g_game_state.jokers.joker_count; i++) joker_types[i] = g_game_state.jokers.jokers[i].type;
        game_add_new_joker(game_util_get_new_joker_type_of_rarity(joker_types, g_game_state.jokers.joker_count, res.create_joker_rarity));
    }

    if (res.level_up_all_hands)
    {
        // one Planet per poker hand
        for (int p = 0; p < PLANET_TYPE_COUNT; p++)
        {
            int poker_hand = g_planet_types[p].poker_hand;
            g_game_state.poker_hand_base_chips[poker_hand] += g_planet_types[p].chips;
            g_game_state.poker_hand_base_mult[poker_hand] += g_planet_types[p].mult;
            g_game_state.poker_hand_level[poker_hand]++;
        }
    }

    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
    {
        event_add_shake_item(&(g_game_state.jokers.jokers[i].draw), 20);
    }
    game_set_initial_final_joker_position();
    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, 0, 0, 0, 10);
}

static struct DrawObject *automated_event_used_consumable_draw()
{
    return g_automated_event->spectral != NULL ? &g_automated_event->spectral->draw : &g_automated_event->tarot->draw;
}

bool automated_event_use_tarot()
{
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE()
    {
        g_automated_event->params[0] = g_game_state.input_focused_zone;

        g_game_state.input_focused_zone = -1;
        g_automated_event->spectral = NULL;

        switch(g_automated_event->params[0])
        {
            case INPUT_FOCUSED_ZONE_CONSUMABLES:
            {
                struct ConsumableItem *item = &(g_game_state.consumables.items[g_game_state.highlighted_item]);
                if (item->type == ITEM_TYPE_SPECTRAL) g_automated_event->spectral = &(item->spectral);
                g_automated_event->tarot = &(item->tarot);
                break;
            }
            case INPUT_FOCUSED_ZONE_SHOP_SINGLES:
            {
                struct Item *item = &(g_game_state.shop.items[g_game_state.highlighted_item]);
                if (item->type == ITEM_TYPE_SPECTRAL) g_automated_event->spectral = &(item->info.spectral);
                g_automated_event->tarot = &(item->info.tarot);
                break;
            }
            case INPUT_FOCUSED_ZONE_BOOSTER_ITEMS:
            {
                struct Item *item = &(g_game_state.shop.booster_items[g_game_state.highlighted_item]);
                if (item->type == ITEM_TYPE_SPECTRAL) g_automated_event->spectral = &(item->info.spectral);
                g_automated_event->tarot = &(item->info.tarot);
                break;
            }
            default:
            {
                break;
            }
        }
        if (g_automated_event->spectral == NULL)
        {
            g_game_state.tarots_used++;
        }

        event_add_shake_item(automated_event_used_consumable_draw(), 30);
    }

    AUTO_EVENT_STAGE_WAIT(20)

    AUTO_EVENT_STAGE()
    {
        event_add_interpolate_value(&(automated_event_used_consumable_draw()->white_factor), 0.0f, 1.0f, 20);

        AUTO_EVENT_SET_VAL(USE_TAROT_CREATE_CONSUMABLES, 0)

        if (g_automated_event->spectral != NULL)
        {
            automated_event_apply_spectral(g_automated_event->spectral->type);
        }
        else switch (g_automated_event->tarot->type)
        {
            case TAROT_TYPE_FOOL:
            {
                AUTO_EVENT_SET_VAL(USE_TAROT_CREATE_CONSUMABLES, USE_TAROT_CREATE_CONSUMABLES_VALUE_LAST)
                break;
            }
            case TAROT_TYPE_MAGICIAN:
            {
                for (int i = 0; i < g_game_state.hand.card_count; i++)
                {
                    if (g_game_state.hand.cards[i]->selected)
                    {
                        g_game_state.hand.cards[i]->enhancement = CARD_ENHANCEMENT_LUCKY;
                        g_game_state.hand.cards[i]->selected = false;
                        event_add_shake_item(&(g_game_state.hand.cards[i]->draw), 20);
                    }
                }
                g_game_state.selected_cards_count = 0;

                g_game_state.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_MAGICIAN;
                break;
            }
            case TAROT_TYPE_PRIESTESS:
            {
                AUTO_EVENT_SET_VAL(USE_TAROT_CREATE_CONSUMABLES, USE_TAROT_CREATE_CONSUMABLES_VALUE_PLANETS)

                g_game_state.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_PRIESTESS;
                break;
            }
            case TAROT_TYPE_EMPRESS:
            {
                for (int i = 0; i < g_game_state.hand.card_count; i++)
                {
                    if (g_game_state.hand.cards[i]->selected)
                    {
                        g_game_state.hand.cards[i]->enhancement = CARD_ENHANCEMENT_MULT;
                        g_game_state.hand.cards[i]->selected = false;
                        event_add_shake_item(&(g_game_state.hand.cards[i]->draw), 20);
                    }
                }
                g_game_state.selected_cards_count = 0;

                g_game_state.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_EMPRESS;
                break;
            }
            case TAROT_TYPE_EMPEROR:
            {
                AUTO_EVENT_SET_VAL(USE_TAROT_CREATE_CONSUMABLES, USE_TAROT_CREATE_CONSUMABLES_VALUE_TAROTS)

                g_game_state.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_EMPEROR;
                break;
            }
            case TAROT_TYPE_HIEROPHANT:
            {
                for (int i = 0; i < g_game_state.hand.card_count; i++)
                {
                    if (g_game_state.hand.cards[i]->selected)
                    {
                        g_game_state.hand.cards[i]->enhancement  = CARD_ENHANCEMENT_BONUS;
                        g_game_state.hand.cards[i]->selected = false;
                        event_add_shake_item(&(g_game_state.hand.cards[i]->draw), 20);
                    }
                }
                g_game_state.selected_cards_count = 0;

                g_game_state.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_HIEROPHANT;
                break;
            }
            case TAROT_TYPE_LOVERS:
            {
                for (int i = 0; i < g_game_state.hand.card_count; i++)
                {
                    if (g_game_state.hand.cards[i]->selected)
                    {
                        g_game_state.hand.cards[i]->enhancement  = CARD_ENHANCEMENT_WILD;
                        g_game_state.hand.cards[i]->selected = false;
                        event_add_shake_item(&(g_game_state.hand.cards[i]->draw), 20);
                    }
                }
                g_game_state.selected_cards_count = 0;

                g_game_state.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_LOVERS;
                break;
            }
            case TAROT_TYPE_CHARIOT:
            {
                for (int i = 0; i < g_game_state.hand.card_count; i++)
                {
                    if (g_game_state.hand.cards[i]->selected)
                    {
                        g_game_state.hand.cards[i]->enhancement  = CARD_ENHANCEMENT_STEEL;
                        g_game_state.hand.cards[i]->selected = false;
                        event_add_shake_item(&(g_game_state.hand.cards[i]->draw), 20);
                    }
                }
                g_game_state.selected_cards_count = 0;

                g_game_state.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_CHARIOT;
                break;
            }
            case TAROT_TYPE_JUSTICE:
            {
                for (int i = 0; i < g_game_state.hand.card_count; i++)
                {
                    if (g_game_state.hand.cards[i]->selected)
                    {
                        g_game_state.hand.cards[i]->enhancement  = CARD_ENHANCEMENT_GLASS;
                        g_game_state.hand.cards[i]->selected = false;
                        event_add_shake_item(&(g_game_state.hand.cards[i]->draw), 20);
                    }
                }
                g_game_state.selected_cards_count = 0;

                g_game_state.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_JUSTICE;
                break;
            }
            case TAROT_TYPE_HERMIT:
            {
                if (g_game_state.wealth > 0)
                {
                    g_game_state.wealth += g_game_state.wealth > 20 ? 20 : g_game_state.wealth;
                }

                g_game_state.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_HERMIT;
                break;
            }
            case TAROT_TYPE_WHEEL_FORTUNE:
            {
                bool hit = false;
                if (game_util_chance_occurs(1, 4))
                {
                    int possible_jokers[100];
                    int possible_jokers_count = 0;

                    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
                    {
                        if (g_game_state.jokers.jokers[i].edition == CARD_EDITION_BASE)
                        {
                            possible_jokers[possible_jokers_count] = i;
                            possible_jokers_count++;
                        }
                    }

                    if (possible_jokers_count > 0)
                    {
                        int joker_index = possible_jokers[game_util_rand(0, possible_jokers_count - 1)];
                        struct Joker *joker = &(g_game_state.jokers.jokers[joker_index]);
                        // Vanilla poll_edition(guaranteed=true, no_neg=true): 50% Foil, 35% Holo, 15% Poly
                        int random_number = game_util_rand(0, 99);
                        if (random_number < 50)
                        {
                            joker->edition = CARD_EDITION_FOIL;
                        }
                        else if (random_number < 50+35)
                        {
                            joker->edition = CARD_EDITION_HOLOGRAPHIC;
                        }
                        else
                        {
                            joker->edition = CARD_EDITION_POLYCHROME;
                        }
                        event_add_shake_item(&(joker->draw), 20);
                        hit = true;
                    }
                }
                if (!hit)
                {
                    event_add_show_text(0, EVENT_CARD_LOCATION_CONSUMABLES, SCORE_NUMBER_TEXT_TAROT, "Nope!", 40);
                }

                g_game_state.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_WHEEL_FORTUNE;
                break;
            }
            case TAROT_TYPE_STRENGTH:
            {
                for (int i = 0; i < g_game_state.hand.card_count; i++)
                {
                    if (g_game_state.hand.cards[i]->selected)
                    {
                        g_game_state.hand.cards[i]->rank++;
                        if (g_game_state.hand.cards[i]->rank > CARD_RANK_ACE) g_game_state.hand.cards[i]->rank = 0;
                        g_game_state.hand.cards[i]->selected = false;
                        event_add_shake_item(&(g_game_state.hand.cards[i]->draw), 20);
                    }
                }
                g_game_state.selected_cards_count = 0;

                g_game_state.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_STRENGTH;
                break;
            }
            case TAROT_TYPE_HANGED_MAN:
            {
                int count = 0;
                int card_indexes[2];
                struct Card *cards[2];
                for (int i = 0; i < g_game_state.hand.card_count; i++)
                {
                    if (g_game_state.hand.cards[i]->selected)
                    {
                        card_indexes[count] = i;
                        cards[count] = g_game_state.hand.cards[i];
                        count++;
                    }
                }
                g_game_state.selected_cards_count = 0;

                for(int i = 0; i < count; i++)
                {
                    game_discard_card(card_indexes[i] - i);
                    game_remove_card_from_full_deck(cards[i]);
                }

                event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, -1, 0, 0, 20);

                g_game_state.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_HANGED_MAN;
                break;
            }
            case TAROT_TYPE_DEATH:
            {
                // Vanilla: every selected card except the rightmost becomes
                // a copy of the rightmost one (positional, not selection order)
                int rightmost = -1;
                for (int i = 0; i < g_game_state.hand.card_count; i++)
                {
                    if (g_game_state.hand.cards[i]->selected) rightmost = i;
                }

                if (rightmost >= 0)
                {
                    for (int i = 0; i < g_game_state.hand.card_count; i++)
                    {
                        if (i == rightmost || !g_game_state.hand.cards[i]->selected) continue;

                        struct DrawObject draw = g_game_state.hand.cards[i]->draw;
                        *(g_game_state.hand.cards[i]) = *(g_game_state.hand.cards[rightmost]);
                        g_game_state.hand.cards[i]->draw = draw;
                        g_game_state.hand.cards[i]->selected = false;
                        event_add_shake_item(&(g_game_state.hand.cards[i]->draw), 20);
                    }
                    g_game_state.hand.cards[rightmost]->selected = false;
                    event_add_shake_item(&(g_game_state.hand.cards[rightmost]->draw), 20);
                }

                g_game_state.selected_cards_count = 0;

                g_game_state.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_DEATH;
                break;
            }
            case TAROT_TYPE_TEMPERANCE:
            {
                int joker_value = 0;
                for (int i = 0; i < g_game_state.jokers.joker_count; i++)
                {
                    joker_value += game_util_get_joker_sell_price(&(g_game_state.jokers.jokers[i]));
                }
                g_game_state.wealth += MIN(joker_value, 50);

                g_game_state.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_TEMPERANCE;
                break;
            }
            case TAROT_TYPE_DEVIL:
            {
                for (int i = 0; i < g_game_state.hand.card_count; i++)
                {
                    if (g_game_state.hand.cards[i]->selected)
                    {
                        g_game_state.hand.cards[i]->enhancement  = CARD_ENHANCEMENT_GOLD;
                        g_game_state.hand.cards[i]->selected = false;
                        event_add_shake_item(&(g_game_state.hand.cards[i]->draw), 20);
                    }
                }
                g_game_state.selected_cards_count = 0;

                g_game_state.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_DEVIL;
                break;
            }
            case TAROT_TYPE_TOWER:
            {
                for (int i = 0; i < g_game_state.hand.card_count; i++)
                {
                    if (g_game_state.hand.cards[i]->selected)
                    {
                        g_game_state.hand.cards[i]->enhancement  = CARD_ENHANCEMENT_STONE;
                        g_game_state.hand.cards[i]->selected = false;
                        event_add_shake_item(&(g_game_state.hand.cards[i]->draw), 20);
                    }
                }
                g_game_state.selected_cards_count = 0;

                g_game_state.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_TOWER;
                break;
            }
            case TAROT_TYPE_STAR:
            {
                for (int i = 0; i < g_game_state.hand.card_count; i++)
                {
                    if (g_game_state.hand.cards[i]->selected)
                    {
                        g_game_state.hand.cards[i]->suit  = CARD_SUIT_DIAMONDS;
                        g_game_state.hand.cards[i]->selected = false;
                        event_add_shake_item(&(g_game_state.hand.cards[i]->draw), 20);
                    }
                }
                g_game_state.selected_cards_count = 0;

                g_game_state.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_STAR;
                break;
            }
            case TAROT_TYPE_MOON:
            {
                for (int i = 0; i < g_game_state.hand.card_count; i++)
                {
                    if (g_game_state.hand.cards[i]->selected)
                    {
                        g_game_state.hand.cards[i]->suit  = CARD_SUIT_CLUBS;
                        g_game_state.hand.cards[i]->selected = false;
                        event_add_shake_item(&(g_game_state.hand.cards[i]->draw), 20);
                    }
                }
                g_game_state.selected_cards_count = 0;

                g_game_state.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_MOON;
                break;
            }
            case TAROT_TYPE_SUN:
            {
                for (int i = 0; i < g_game_state.hand.card_count; i++)
                {
                    if (g_game_state.hand.cards[i]->selected)
                    {
                        g_game_state.hand.cards[i]->suit  = CARD_SUIT_HEARTS;
                        g_game_state.hand.cards[i]->selected = false;
                        event_add_shake_item(&(g_game_state.hand.cards[i]->draw), 20);
                    }
                }
                g_game_state.selected_cards_count = 0;

                g_game_state.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_SUN;
                break;
            }
            case TAROT_TYPE_JUDGEMENT:
            {
                int joker_types[100];
                for(int i = 0; i < g_game_state.jokers.joker_count; i++) { joker_types[i] = g_game_state.jokers.jokers[i].type; }
                game_add_new_joker(game_util_get_new_joker_type(joker_types, g_game_state.jokers.joker_count, false));
                event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, 0, 0, 0, 10);

                g_game_state.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_JUDGEMENT;
                break;
            }
            case TAROT_TYPE_WORLD:
            {
                for (int i = 0; i < g_game_state.hand.card_count; i++)
                {
                    if (g_game_state.hand.cards[i]->selected)
                    {
                        g_game_state.hand.cards[i]->suit  = CARD_SUIT_SPADES;
                        g_game_state.hand.cards[i]->selected = false;
                        event_add_shake_item(&(g_game_state.hand.cards[i]->draw), 20);
                    }
                }
                g_game_state.selected_cards_count = 0;

                g_game_state.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_WORLD;
                break;
            }
        }
    }

    AUTO_EVENT_STAGE_WAIT(21)

    AUTO_EVENT_STAGE()
    {
        switch(g_automated_event->params[0])
        {
            case INPUT_FOCUSED_ZONE_CONSUMABLES:
            {
                for(int j = g_game_state.highlighted_item+1; j < g_game_state.consumables.item_count; j++)
                {
                    g_game_state.consumables.items[j - 1] = g_game_state.consumables.items[j];
                }
                g_game_state.consumables.item_count--;

                g_game_state.highlighted_item--;
                if (g_game_state.highlighted_item < 0) g_game_state.highlighted_item = 0;

                game_set_initial_final_consumable_position();

                event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
                break;
            }
            case INPUT_FOCUSED_ZONE_SHOP_SINGLES:
            {
                g_game_state.shop.items[g_game_state.highlighted_item].available = false;
                g_game_state.shop.item_count--;
                break;
            }
            case INPUT_FOCUSED_ZONE_BOOSTER_ITEMS:
            {
                g_game_state.shop.booster_items[g_game_state.highlighted_item].available = false;
                g_game_state.shop.booster_item_count--;
                break;
            }
            default:
            {
                break;
            }
        }
        game_set_card_hand_positions();
    }

    AUTO_EVENT_STAGE_WAIT(10)

    AUTO_EVENT_STAGE()
    {
        if (AUTO_EVENT_VAL(USE_TAROT_CREATE_CONSUMABLES) == 0)
        {
            AUTO_EVENT_GO_TO_STAGE(USE_TAROT_END)
        }
    }

    // Create consumable
    AUTO_EVENT_STAGE()
    {
        switch(AUTO_EVENT_VAL(USE_TAROT_CREATE_CONSUMABLES))
        {
            case USE_TAROT_CREATE_CONSUMABLES_VALUE_LAST:
            {
                if (game_util_has_room_in_consumables())
                {
                    if (g_game_state.last_used_consumable_item_type == ITEM_TYPE_TAROT)
                    {
                        g_game_state.consumables.items[g_game_state.consumables.item_count].type = ITEM_TYPE_TAROT;
                        game_init_tarot(&(g_game_state.consumables.items[g_game_state.consumables.item_count].tarot), g_game_state.last_used_consumable_tarot_planet_type, CARD_EDITION_BASE);
                        game_set_object_off_screen(&(g_game_state.consumables.items[g_game_state.consumables.item_count].tarot.draw));
                        g_game_state.consumables.item_count++;
                    }
                    else
                    {
                        g_game_state.consumables.items[g_game_state.consumables.item_count].type = ITEM_TYPE_PLANET;
                        game_init_planet(&(g_game_state.consumables.items[g_game_state.consumables.item_count].planet), g_game_state.last_used_consumable_tarot_planet_type, CARD_EDITION_BASE);
                        game_set_object_off_screen(&(g_game_state.consumables.items[g_game_state.consumables.item_count].planet.draw));
                        g_game_state.consumables.item_count++;
                    }
                    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
                }
                break;
            }
            case USE_TAROT_CREATE_CONSUMABLES_VALUE_TAROTS:
            {
                if (game_util_has_room_in_consumables())
                {
                    int empty_slots = g_game_state.consumable_slots - g_game_state.consumables.item_count;
                    for(int i = 0; i < MIN(2, empty_slots); i++)
                    {
                        int excluded_tarots[100];
                        int excluded_tarots_count = 0;
                        for (int j = 0; j < g_game_state.consumables.item_count; j++) { if (g_game_state.consumables.items[j].type == ITEM_TYPE_TAROT) {excluded_tarots[excluded_tarots_count++] = g_game_state.consumables.items[j].tarot.type;} }
                        int tarot_type = game_util_get_new_tarot_type(excluded_tarots, excluded_tarots_count);
                        g_game_state.consumables.items[g_game_state.consumables.item_count].type = ITEM_TYPE_TAROT;
                        game_init_tarot(&(g_game_state.consumables.items[g_game_state.consumables.item_count].tarot), tarot_type, CARD_EDITION_BASE);
                        game_set_object_off_screen(&(g_game_state.consumables.items[g_game_state.consumables.item_count].tarot.draw));
                        g_game_state.consumables.item_count++;
                    }
                    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
                }
                break;
            }
            case USE_TAROT_CREATE_CONSUMABLES_VALUE_PLANETS:
            {
                if (game_util_has_room_in_consumables())
                {
                    int empty_slots = g_game_state.consumable_slots - g_game_state.consumables.item_count;
                    for(int i = 0; i < MIN(2, empty_slots); i++)
                    {
                        int excluded_planets[100];
                        int excluded_planet_count = 0;
                        for (int j = 0; j < g_game_state.consumables.item_count; j++) { if (g_game_state.consumables.items[j].type == ITEM_TYPE_PLANET) {excluded_planets[excluded_planet_count++] = g_game_state.consumables.items[j].planet.type;} }
                        int planet_type = game_util_get_new_planet_type(excluded_planets, excluded_planet_count);
                        g_game_state.consumables.items[g_game_state.consumables.item_count].type = ITEM_TYPE_PLANET;
                        game_init_planet(&(g_game_state.consumables.items[g_game_state.consumables.item_count].planet), planet_type, CARD_EDITION_BASE);
                        game_set_object_off_screen(&(g_game_state.consumables.items[g_game_state.consumables.item_count].planet.draw));
                        g_game_state.consumables.item_count++;
                    }
                    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
                }
                break;
            }
        }
    }

    AUTO_EVENT_STAGE_WAIT(10)

    AUTO_EVENT_NAMED_STAGE(USE_TAROT_END)
    {
        if (g_automated_event->params[0] == INPUT_FOCUSED_ZONE_CONSUMABLES && g_game_state.consumables.item_count > 0)
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
        }
        else if (g_automated_event->params[0] == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS)
        {
            // Check if all items picked
            if (g_game_state.shop.booster_total_items - g_game_state.shop.booster_item_count == (g_game_state.shop.opened_booster.size == BOOSTER_PACK_SIZE_MEGA ? 2 : 1))
            {
                game_finish_booster_pack();
            }
            else
            {
                g_game_state.highlighted_item = game_util_get_first_shop_booster_item_index();
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
            }
        }
        else
        {
            g_game_state.input_focused_zone = game_util_get_default_focus_zone();
        }
    }

    AUTO_EVENT_END()

    return true;
}

#define CEREMONIAL_DAGGER_INDEX 0

bool automated_event_ceremonial_dagger()
{
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE()
    {
        if (AUTO_EVENT_VAL(CEREMONIAL_DAGGER_INDEX) == g_game_state.jokers.joker_count - 1 ||
            !stake_joker_can_destroy(&g_game_state.jokers.jokers[AUTO_EVENT_VAL(CEREMONIAL_DAGGER_INDEX) + 1]))
        {
            AUTO_EVENT_GO_TO_END()
        }
    }

    AUTO_EVENT_STAGE()
    {
        event_add_shake_joker(AUTO_EVENT_VAL(CEREMONIAL_DAGGER_INDEX), 60);
        event_add(EVENT_MOVE_CARD, 0, EVENT_CARD_LOCATION_JOKER, AUTO_EVENT_VAL(CEREMONIAL_DAGGER_INDEX), g_game_state.jokers.jokers[AUTO_EVENT_VAL(CEREMONIAL_DAGGER_INDEX) + 1].draw.x - (CARD_WIDTH / 2), g_game_state.jokers.jokers[AUTO_EVENT_VAL(CEREMONIAL_DAGGER_INDEX) + 1].draw.y, 10);
    }

    AUTO_EVENT_STAGE_WAIT(10)

    AUTO_EVENT_STAGE()
    {
        int mult = game_util_get_joker_sell_price(&(g_game_state.jokers.jokers[AUTO_EVENT_VAL(CEREMONIAL_DAGGER_INDEX) + 1])) * 2;
        g_game_state.jokers.jokers[AUTO_EVENT_VAL(CEREMONIAL_DAGGER_INDEX)].param1 += mult;
        event_add_show_number((double)mult, AUTO_EVENT_VAL(CEREMONIAL_DAGGER_INDEX), EVENT_CARD_LOCATION_JOKER, SCORE_NUMBER_ADD_MULT, 20);
    }

    AUTO_EVENT_STAGE_WAIT(20)

    AUTO_EVENT_STAGE()
    {
        game_remove_joker(AUTO_EVENT_VAL(CEREMONIAL_DAGGER_INDEX) + 1);

        game_set_initial_final_joker_position();
        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, 0, 0, 0, 10);
    }

    AUTO_EVENT_STAGE_WAIT(10)

    AUTO_EVENT_END()

    return true;
}

#define SELECT_BLIND_CURRENT_JOKER  0

// Select blind events

bool automated_event_select_blind()
{
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE()
    {
        AUTO_EVENT_SET_VAL(SELECT_BLIND_CURRENT_JOKER, 0)

        if (g_game_state.jokers.joker_count == 0)
        {
            AUTO_EVENT_GO_TO_STAGE(AFTER_JOKERS)
        }
    }

    AUTO_EVENT_NAMED_STAGE(JOKER)
    {
        int j_idx = AUTO_EVENT_VAL(SELECT_BLIND_CURRENT_JOKER);
        switch(game_util_get_joker_type(j_idx))
        {
            case JOKER_TYPE_MARBLE_JOKER:
            {
                event_add_shake_joker(j_idx, 30);
                event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_BLUE, "+1 Stone", 30);
                struct Card *card = game_set_new_card();
                if (card != NULL)
                {
                    memset(card, 0, sizeof(*card));
                    card->edition = CARD_EDITION_BASE;
                    card->enhancement = CARD_ENHANCEMENT_STONE;
                    card->extra_chips = 0;
                    card->rank = rng_range(RNG_STREAM_OTHER, 0, 12);
                    card->suit = rng_range(RNG_STREAM_OTHER, 0, 3);
                    game_add_card_to_full_deck(card);
                }
                AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, 30)
                break;
            }
            case JOKER_TYPE_CARTOMANCER:
            {
                if (game_util_has_room_in_consumables())
                {
                    event_add_pop_joker(j_idx, 30);
                    event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_TAROT, "+1 Tarot", 30);
                    game_add_random_tarot_consumable();
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, 30)
                }
                break;
            }
            case JOKER_TYPE_BURGLAR:
                // The +3 hands / 0 discards effect is applied in
                // game_start_ingame() via game_util_get_hands()/get_discards()
                // (this event runs before those are recomputed).
                event_add_shake_joker(j_idx, 30);
                event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_BLUE, "+3 Hands", 30);
                AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, 30)
                break;
            case JOKER_TYPE_RIFF_RAFF:
            {
                int joker_types[100];
                int spawned = 0;
                for(int i = 0; i < g_game_state.jokers.joker_count; i++) { joker_types[i] = g_game_state.jokers.jokers[i].type; }
                for(int i = 0; i < 2; i++)
                {
                    if (!game_util_has_room_in_jokers()) break;
                    int new_joker_type = game_util_get_new_joker_type(joker_types, g_game_state.jokers.joker_count, true);
                    g_game_state.jokers.jokers[g_game_state.jokers.joker_count].type = new_joker_type;
                    g_game_state.jokers.jokers[g_game_state.jokers.joker_count].edition = CARD_EDITION_BASE;
                    g_game_state.jokers.jokers[g_game_state.jokers.joker_count].sell_bonus = 0;
                    stake_clear_joker_stickers(&(g_game_state.jokers.jokers[g_game_state.jokers.joker_count]));
                    game_init_joker(&(g_game_state.jokers.jokers[g_game_state.jokers.joker_count]));
                    game_set_object_off_screen(&(g_game_state.jokers.jokers[g_game_state.jokers.joker_count].draw));
                    joker_types[g_game_state.jokers.joker_count] = new_joker_type;
                    g_game_state.jokers.joker_count++;
                    spawned++;
                }
                if (spawned > 0)
                {
                    event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_BLUE, "+1 Joker", 30);
                }
                event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, 0, 0, 0, 10);
                break;
            }
            default:
                break;
        }

        // Non-Blueprint-copied select-blind triggers
        switch(game_util_get_real_joker_type(j_idx))
        {
            case JOKER_TYPE_CEREMONIAL_DAGGER:
                AUTO_EVENT_CALL(AUTOMATED_EVENT_CEREMONIAL_DAGGER, 1, j_idx);
                break;
            case JOKER_TYPE_MADNESS:
            {
                if (!blind_current_is_boss(&g_game_state))
                {
                    int destroyed = stake_madness_on_select_blind(&g_game_state, j_idx, false);
                    if (destroyed >= 0)
                    {
                        if (destroyed < j_idx)
                        {
                            j_idx--;
                            AUTO_EVENT_DEC(SELECT_BLIND_CURRENT_JOKER)
                        }
                        game_set_initial_final_joker_position();
                        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, 0, 0, 0, 10);
                    }
                    event_add_pop_joker(j_idx, 30);
                    {
                        char msg[24];
                        snprintf(msg, sizeof(msg), "X%g Mult", (double)g_game_state.jokers.jokers[j_idx].param1 / 100.0);
                        event_add_show_text_joker(j_idx, SCORE_NUMBER_TEXT_RED, msg, 30);
                    }
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, 30)
                }
                break;
            }
            default:
                break;
        }
    }

    AUTO_EVENT_STAGE()
    {
        AUTO_EVENT_INC(SELECT_BLIND_CURRENT_JOKER)
        if (AUTO_EVENT_VAL(SELECT_BLIND_CURRENT_JOKER) < g_game_state.jokers.joker_count)
        {
            AUTO_EVENT_GO_TO_STAGE(JOKER)
        }
    }

    AUTO_EVENT_NAMED_STAGE(AFTER_JOKERS)
    {
        game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND);
    }

    AUTO_EVENT_END()

    return true;
}

bool automated_event_open_booster()
{
    AUTO_EVENT_START()

    // Rip the booster

    AUTO_EVENT_STAGE()
    {
        bool from_tag = (g_automated_event->params[0] == 1);
        if (!from_tag)
        {
            g_game_state.wealth -= game_util_get_shop_booster_buy_price(g_game_state.highlighted_item);
            shop_inflate(&g_game_state);
        }

        // Hallucination: 1 in 2 chance to create a Tarot when any Booster Pack opens
        // (Blueprint/Brainstorm compatible)
        for (int i = 0; i < g_game_state.jokers.joker_count; i++)
        {
            if (game_util_get_joker_type(i) == JOKER_TYPE_HALLUCINATION &&
                game_util_has_room_in_consumables() &&
                game_util_chance_occurs(1, 2))
            {
                game_add_random_tarot_consumable();
                event_add_pop_joker(i, 30);
                event_add_show_text_joker(i, SCORE_NUMBER_TEXT_TAROT, "+1 Tarot", 30);
            }
        }

        game_util_copy_deck(&g_game_state.full_deck, &g_game_state.current_deck);
        game_util_shuffle_deck(&g_game_state.current_deck);
        g_game_state.hand.card_count = 0;
        g_game_state.played_hand.card_count = 0;
    }

    AUTO_EVENT_STAGE_WAIT(30)

    // Go to the substage

    AUTO_EVENT_STAGE()
    {
        bool from_tag = (g_automated_event->params[0] == 1);
        if (from_tag)
        {
            g_game_state.shop.opened_booster.type = g_automated_event->params[1];
            g_game_state.shop.opened_booster.size = g_automated_event->params[2];
        }
        else
        {
            g_game_state.shop.opened_booster.type = g_game_state.shop.boosters[g_game_state.highlighted_item].booster.type;
            g_game_state.shop.opened_booster.size = g_game_state.shop.boosters[g_game_state.highlighted_item].booster.size;

            g_game_state.shop.boosters[g_game_state.highlighted_item].available = false;
            g_game_state.shop.booster_count--;
        }

        if (g_game_state.shop.opened_booster.type == BOOSTER_PACK_TYPE_ARCANA ||
            g_game_state.shop.opened_booster.type == BOOSTER_PACK_TYPE_SPECTRAL)
        {
            game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_BOOSTER_HAND);
            g_automated_event->params[0] = game_util_get_hand_size();
            game_util_copy_deck(&g_game_state.full_deck, &g_game_state.current_deck);
            game_util_shuffle_deck(&g_game_state.current_deck);
            game_set_hand_y(DRAW_HAND_Y_IN_BOOSTER);
        }
        else
        {
            game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND);
            AUTO_EVENT_GO_TO_STAGE(DRAW_ITEM)
        }
    }

    // Draw hand

    AUTO_EVENT_NAMED_STAGE(DRAW_CARD)
    {
        game_draw_card_into_hand();
        game_sort_hand();
        g_automated_event->params[0]--;

        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, 0, 0, 0, DRAW_TIMESPAN);
    }

    AUTO_EVENT_STAGE_WAIT(DRAW_TIMESPAN)

    AUTO_EVENT_STAGE()
    {
        if (g_automated_event->params[0] > 0)
        {
            AUTO_EVENT_GO_TO_STAGE(DRAW_CARD)
        }
    }

    // Draw items

    AUTO_EVENT_NAMED_STAGE(DRAW_ITEM)
    {

    }

    AUTO_EVENT_END()

    return true;
}

bool automated_event_add_booster_card()
{
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE()
    {
        g_game_state.shop.booster_items[g_game_state.highlighted_item].info.card.draw.final_x = DRAW_DECK_X;
        g_game_state.shop.booster_items[g_game_state.highlighted_item].info.card.draw.final_y = DRAW_DECK_Y;

        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_BOOSTER_ITEMS, 0, 0, 0, 10);
    }

    AUTO_EVENT_STAGE_WAIT(10)

    AUTO_EVENT_STAGE()
    {
        struct Card *card = game_set_new_card();
        if (card != NULL)
        {
            card->edition = g_game_state.shop.booster_items[g_game_state.highlighted_item].info.card.edition;
            card->enhancement = g_game_state.shop.booster_items[g_game_state.highlighted_item].info.card.enhancement;
            card->extra_chips = 0;
            card->rank = g_game_state.shop.booster_items[g_game_state.highlighted_item].info.card.rank;
            card->suit = g_game_state.shop.booster_items[g_game_state.highlighted_item].info.card.suit;
            game_add_card_to_full_deck(card);
        }

        g_game_state.stats.cards_purchased++;

        g_game_state.shop.booster_items[g_game_state.highlighted_item].available = false;
        g_game_state.shop.booster_item_count--;
        g_game_state.highlighted_item = game_util_get_first_shop_booster_item_index();

        // Check if all items picked
        if (g_game_state.shop.booster_total_items - g_game_state.shop.booster_item_count == (g_game_state.shop.opened_booster.size == BOOSTER_PACK_SIZE_MEGA ? 2 : 1))
        {
            game_finish_booster_pack();
        }
    }

    AUTO_EVENT_END()

    return true;
}

// ############################
//      Generic functions
// ############################

void automated_event_set(int event_id, int num_params, ...)
{
    g_automated_event_stack_pos = 0;
    g_automated_event = &(g_automated_event_stack[0]);
    g_automated_event->event_id = event_id;
    g_automated_event->stage = 0;
    g_automated_event->frame_count = 0;

    va_list arguments;

    va_start(arguments, num_params);
    for(int i = 0; i < num_params; i++)
    {
        g_automated_event->params[i] = va_arg(arguments, int);
    }
    va_end(arguments);

    DEBUG_PRINTF("AUTO EVENT set %d\n", event_id);
}

void automated_event_push(int event_id, int num_params, ...)
{
    g_automated_event_stack_pos++;
    // g_automated_event = &(g_automated_event_stack[g_automated_event_stack_pos]);
    g_automated_event_stack[g_automated_event_stack_pos].event_id = event_id;
    g_automated_event_stack[g_automated_event_stack_pos].stage = 0;
    g_automated_event_stack[g_automated_event_stack_pos].frame_count = 0;

    va_list arguments;

    va_start(arguments, num_params);
    for(int i = 0; i < num_params; i++)
    {
        g_automated_event_stack[g_automated_event_stack_pos].params[i] = va_arg(arguments, int);
    }
    va_end(arguments);

    DEBUG_PRINTF("AUTO EVENT push %d\n", event_id);
}

void automated_event_pop()
{
    DEBUG_PRINTF("AUTO EVENT pop %d\n", g_automated_event_stack[g_automated_event_stack_pos].event_id);

    if (g_automated_event_stack_pos > -1)
    {
        g_automated_event_stack_pos--;
    }

    if (g_automated_event_stack_pos >= 0)
    {
        // g_automated_event = &(g_automated_event_stack[g_automated_event_stack_pos]);

        DEBUG_PRINTF("AUTO EVENT back to %d\n", g_automated_event_stack[g_automated_event_stack_pos].event_id);
    }
    else
    {
        // g_automated_event = NULL;
        DEBUG_PRINTF("AUTO EVENT no event\n");
    }
}

bool automated_event_run()
{
    if (g_automated_event_stack_pos < 0) return false;

    g_automated_event = &(g_automated_event_stack[g_automated_event_stack_pos]);

    bool in_event = (g_automated_event->event_id != AUTOMATED_EVENT_NONE);
    bool block_input = false;

    if (g_automated_event->event_id != AUTOMATED_EVENT_NONE)
    {
        block_input = g_automated_event_types[g_automated_event->event_id].func();
    }

    if (in_event)
    {
        g_automated_event->frame_count++;
    }

    return block_input;
}
