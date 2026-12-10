// Entity events

#include "global.h"

struct Event
{
    bool active;

    int type, sub_type;
    int card_location;
    int card_index;
    struct Position position;
    double number;
    int duration;
    int current_time;
    int popup;          // EVENT_SHOW_NUMBER: score_number ring slot
    char text[32];      // EVENT_SHOW_NUMBER: text popup (empty = formatted number)
    float start_value, end_value;
    float *value_pointer;
    struct DrawObject *draw;
};

void event_init_move_card(int index);
void event_func_move_card(int index);
void event_init_arrange_cards(int index);
void event_func_arrange_cards(int index);
void event_init_show_number(int index);
void event_func_show_number(int index);
void event_init_shake(int index);
void event_func_shake(int index);
void event_init_pop(int index);
void event_func_pop(int index);
void event_init_interpolate_value(int index);
void event_func_interpolate_value(int index);

struct EventType
{
    int type;
    void (*init)(int);
    void (*func)(int);
} g_event_types[EVENT_TYPE_COUNT] = {
    {EVENT_MOVE_CARD, event_init_move_card, event_func_move_card},
    {EVENT_ARRANGE_CARDS, event_init_arrange_cards, event_func_arrange_cards},
    {EVENT_POP_UP_CARD, NULL, NULL},
    {EVENT_SHOW_NUMBER, event_init_show_number, event_func_show_number},
    {EVENT_SHAKE, event_init_shake, event_func_shake},
    {EVENT_INTERPOLATE_VALUE, event_init_interpolate_value, event_func_interpolate_value},
    {EVENT_POP, event_init_pop, event_func_pop}
};

#define MAX_EVENTS      32   // popups roughly double events per trigger; a full pool silently drops events
#define POPUP_QUEUE_MAX 32   // FIFO queue when all SCORE_POPUP_COUNT slots are busy

struct PendingPopup
{
    int sub_type;
    int duration;
    struct Card *card;
    bool fixed;
    float x, y;
    char text[32];
};

static struct PendingPopup g_popup_queue[POPUP_QUEUE_MAX];
static int g_popup_queue_head = 0;
static int g_popup_queue_tail = 0;
static int g_popup_queue_count = 0;

struct Event g_events[MAX_EVENTS];
int g_event_count = 0;

void event_clear_popups(void)
{
    for (int i = 0; i < SCORE_POPUP_COUNT; i++)
    {
        g_game_state.score_number[i].show_score_number = false;
    }
    g_popup_queue_head = 0;
    g_popup_queue_tail = 0;
    g_popup_queue_count = 0;
}

int event_popup_queue_count(void)
{
    return g_popup_queue_count;
}

void event_init()
{
    for(int i = 0; i < MAX_EVENTS; i++)
    {
        g_events[i].active = false;
    }
    g_event_count = 0;
    event_clear_popups();
}

int event_get_empty_slot()
{
    for(int i = 0; i < MAX_EVENTS; i++)
    {
        if (!g_events[i].active)
        {
            return i;
        }
    }

    // No slots available
    DEBUG_PRINTF("ERROR: No slots available for new event\n");
    return -1;
}

int event_add(int type, int sub_type, int card_location, int card_index, float position_x, float position_y, int duration)
{
    int i = event_get_empty_slot();
    if (i != -1)
    {
        g_event_count++;

        g_events[i].active = true;
        g_events[i].type = type;
        g_events[i].sub_type = sub_type;
        g_events[i].card_location = card_location;
        g_events[i].card_index = card_index;
        g_events[i].position.x = position_x;
        g_events[i].position.y = position_y;
        g_events[i].duration = duration;
        g_events[i].current_time = 0;

        g_event_types[g_events[i].type].init(i);
        return i;
    }

    return -1;
}

static int popup_find_free_slot(void)
{
    for (int s = 0; s < SCORE_POPUP_COUNT; s++)
    {
        if (!g_game_state.score_number[s].show_score_number)
        {
            return s;
        }
    }
    return -1;
}

static void event_play_score_sound(int number_type);
extern double g_current_quad_angle;

static int popup_start_now(const struct PendingPopup *p)
{
    int slot = popup_find_free_slot();
    if (slot == -1) return -1;
    int i = event_get_empty_slot();
    if (i == -1) return -1;

    g_event_count++;
    g_events[i].active = true;
    g_events[i].type = EVENT_SHOW_NUMBER;
    g_events[i].sub_type = p->sub_type;
    g_events[i].duration = p->duration;
    g_events[i].current_time = 0;
    g_events[i].popup = slot;
    snprintf(g_events[i].text, sizeof(g_events[i].text), "%s", p->text);

    event_play_score_sound(p->sub_type);

    __typeof__(g_game_state.score_number[0]) *sn = &g_game_state.score_number[slot];
    sn->show_score_number = true;
    sn->score_number_type = p->sub_type;
    sn->card = p->card;
    sn->fixed = p->fixed;
    sn->x = p->x;
    sn->y = p->y;
    snprintf(sn->text, sizeof(sn->text), "%s", p->text);
    sn->back_quad_scale = 0.0;
    g_current_quad_angle += 0.1;
    sn->back_quad_angle = g_current_quad_angle;
    return i;
}

static void popup_drain_queue(void)
{
    while (g_popup_queue_count > 0)
    {
        if (popup_find_free_slot() == -1) break;
        if (event_get_empty_slot() == -1) break;
        struct PendingPopup p = g_popup_queue[g_popup_queue_head];
        g_popup_queue_head = (g_popup_queue_head + 1) % POPUP_QUEUE_MAX;
        g_popup_queue_count--;
        popup_start_now(&p);
    }
}

static int event_add_show(double number, int card_index, int card_location, int type, int duration, const char *text)
{
    struct PendingPopup p;
    memset(&p, 0, sizeof(p));
    p.sub_type = type;
    p.duration = duration;

    switch (card_location)
    {
        case EVENT_CARD_LOCATION_HAND:
            if (card_index >= 0 && card_index < g_game_state.hand.card_count)
                p.card = g_game_state.hand.cards[card_index];
            break;
        case EVENT_CARD_LOCATION_PLAYED:
            if (card_index >= 0 && card_index < g_game_state.played_hand.card_count)
                p.card = g_game_state.played_hand.cards[card_index];
            break;
        case EVENT_CARD_LOCATION_JOKER:
            if (card_index >= 0 && card_index < g_game_state.jokers.joker_count)
            {
                struct Joker *joker = &g_game_state.jokers.jokers[card_index];
                p.fixed = true;
                p.x = joker->draw.x + CARD_WIDTH / 2.0f;
                p.y = joker->draw.y + CARD_HEIGHT + 10.0f;
            }
            break;
        case EVENT_CARD_LOCATION_CONSUMABLES:
            p.fixed = true;
            if (card_index >= 0 && card_index < g_game_state.consumables.item_count)
            {
                struct DrawObject *cd = game_util_get_consumable_draw(&g_game_state.consumables.items[card_index]);
                p.x = cd->x + CARD_WIDTH / 2.0f;
                p.y = cd->y + CARD_HEIGHT + 10.0f;
            }
            else
            {
                p.x = DRAW_CONSUMABLES_X + DRAW_CONSUMABLES_WIDTH / 2.0f;
                p.y = DRAW_CONSUMABLES_y + CARD_HEIGHT + 10.0f;
            }
            break;
    }

    char number_str[24];
    if (text != NULL && text[0] != '\0')
    {
        snprintf(p.text, sizeof(p.text), "%s", text);
    }
    else switch (type)
    {
        case SCORE_NUMBER_ADD_CHIPS:
            format_score(number, number_str, sizeof(number_str));
            snprintf(p.text, sizeof(p.text), "+%s", number_str);
            break;
        case SCORE_NUMBER_ADD_MULT:
            format_score(number, number_str, sizeof(number_str));
            snprintf(p.text, sizeof(p.text), "+%s MULT", number_str);
            break;
        case SCORE_NUMBER_MULT_MULT:
            snprintf(p.text, sizeof(p.text), "x%g MULT", number);
            break;
        case SCORE_NUMBER_ADD_MONEY:
            snprintf(p.text, sizeof(p.text), "$%g", number);
            break;
        case SCORE_NUMBER_AGAIN:
            strcpy(p.text, "AGAIN");
            break;
    }

    // If queue is empty and a slot is free, start immediately; otherwise enqueue FIFO.
    if (g_popup_queue_count == 0)
    {
        int idx = popup_start_now(&p);
        if (idx != -1) return idx;
    }

    if (g_popup_queue_count < POPUP_QUEUE_MAX)
    {
        g_popup_queue[g_popup_queue_tail] = p;
        g_popup_queue_tail = (g_popup_queue_tail + 1) % POPUP_QUEUE_MAX;
        g_popup_queue_count++;
        return 0;
    }

    DEBUG_PRINTF("ERROR: Popup queue full\n");
    return -1;
}

int event_add_show_number(double number, int card_index, int card_location, int number_type, int duration)
{
    return event_add_show(number, card_index, card_location, number_type, duration, "");
}

int event_add_show_number_joker(double number, int joker_index, int number_type, int duration)
{
    return event_add_show(number, joker_index, EVENT_CARD_LOCATION_JOKER, number_type, duration, "");
}

int event_add_show_text(int card_index, int card_location, int text_type, const char *text, int duration)
{
    return event_add_show(0.0, card_index, card_location, text_type, duration, text);
}

int event_add_show_text_joker(int joker_index, int text_type, const char *text, int duration)
{
    return event_add_show(0.0, joker_index, EVENT_CARD_LOCATION_JOKER, text_type, duration, text);
}

int event_add_shake_joker(int joker_index, int duration)
{
    int i = event_get_empty_slot();
    if (i != -1)
    {
        g_event_count++;

        g_events[i].active = true;
        g_events[i].type = EVENT_SHAKE;
        g_events[i].card_location = EVENT_CARD_LOCATION_JOKER;
        g_events[i].card_index = joker_index;
        g_events[i].duration = duration;
        g_events[i].current_time = 0;
        g_events[i].draw = &g_game_state.jokers.jokers[joker_index].draw;

        g_event_types[g_events[i].type].init(i);
        return i;
    }

    return -1;
}

int event_add_shake_item(struct DrawObject *draw, int duration)
{
    int i = event_get_empty_slot();
    if (i != -1)
    {
        g_event_count++;

        g_events[i].active = true;
        g_events[i].type = EVENT_SHAKE;
        g_events[i].duration = duration;
        g_events[i].current_time = 0;
        g_events[i].draw = draw;

        g_event_types[g_events[i].type].init(i);
        return i;
    }

    return -1;
}

int event_add_pop_joker(int joker_index, int duration)
{
    audio_play_sfx(SFX_TIMPANI, 1.0f);
    return event_add_pop_item(&(g_game_state.jokers.jokers[joker_index].draw), duration);
}

int event_add_pop_item(struct DrawObject *draw, int duration)
{
    if (draw == NULL) return -1;

    int i = event_get_empty_slot();
    if (i != -1)
    {
        g_event_count++;

        g_events[i].active = true;
        g_events[i].type = EVENT_POP;
        g_events[i].duration = duration;
        g_events[i].current_time = 0;
        g_events[i].draw = draw;

        g_event_types[g_events[i].type].init(i);
        return i;
    }

    return -1;
}

int event_add_interpolate_value(float *value, float start_y, float end_y, int duration)
{
    int i = event_get_empty_slot();
    if (i != -1)
    {
        g_event_count++;

        g_events[i].active = true;
        g_events[i].type = EVENT_INTERPOLATE_VALUE;
        g_events[i].value_pointer = value;
        g_events[i].start_value = start_y;
        g_events[i].end_value = end_y;
        g_events[i].duration = duration;
        g_events[i].current_time = 0;

        g_event_types[g_events[i].type].init(i);
        return i;
    }

    return -1;
}

void event_remove(int index)
{
    g_events[index].active = false;
    g_event_count--;
}

void event_run()
{
    for(int i = 0; i < MAX_EVENTS; i++)
    {
        if (g_events[i].active)
        {
            DEBUG_PRINTF("Running Event %d\n", g_events[i].type);
            g_event_types[g_events[i].type].func(i);
            if (g_events[i].current_time == g_events[i].duration)
            {
                g_events[i].active = false;
                continue;
            }
            g_events[i].current_time++;
        }
    }
    popup_drain_queue();
}

// Event funcs

float lerp(float start, float end, float t)
{
    if (end == start) return end;
    if (t >= 1.0f) return end;
    return (end - start) * t + start;
}

float lerp4(float a, float b, float t, float exponent)
{
    if (t < 0.0f) return a;
    if (t > 1.0f) return b;

    float normalizedT;
    if (exponent > 0.0f) {
      normalizedT = powf(t, exponent);
    } else if (exponent < 0.0f) {
      normalizedT = 1.0f - powf(1.0f - t, -exponent);
    } else {
      normalizedT = t; // Linear interpolation if exponent is 0
    }

    return (1.0f - normalizedT) * a + normalizedT * b;
}

// EVENT_MOVE_CARD

void event_init_move_card(int index)
{
    struct Event *event = &(g_events[index]);

    switch(event->card_location)
    {
        case EVENT_CARD_LOCATION_HAND:
        {
            g_game_state.hand.cards[event->card_index]->draw.initial_x = g_game_state.hand.cards[event->card_index]->draw.x;
            g_game_state.hand.cards[event->card_index]->draw.initial_y = g_game_state.hand.cards[event->card_index]->draw.y;
            g_game_state.hand.cards[event->card_index]->draw.final_x = event->position.x;
            g_game_state.hand.cards[event->card_index]->draw.final_y = event->position.y;
            break;
        }
        case EVENT_CARD_LOCATION_PLAYED:
        {
            g_game_state.played_hand.cards[event->card_index]->draw.initial_x = g_game_state.played_hand.cards[event->card_index]->draw.x;
            g_game_state.played_hand.cards[event->card_index]->draw.initial_y = g_game_state.played_hand.cards[event->card_index]->draw.y;
            g_game_state.played_hand.cards[event->card_index]->draw.final_x = event->position.x;
            g_game_state.played_hand.cards[event->card_index]->draw.final_y = event->position.y;
            break;
        }
        case EVENT_CARD_LOCATION_JOKER:
        {
            g_game_state.jokers.jokers[event->card_index].draw.initial_x = g_game_state.jokers.jokers[event->card_index].draw.x;
            g_game_state.jokers.jokers[event->card_index].draw.initial_y = g_game_state.jokers.jokers[event->card_index].draw.y;
            g_game_state.jokers.jokers[event->card_index].draw.final_x = event->position.x;
            g_game_state.jokers.jokers[event->card_index].draw.final_y = event->position.y;
            break;
        }
    }
}

void event_func_move_card(int index)
{
    struct Event *event = &(g_events[index]);

    // struct Card *card = NULL;
    struct DrawObject *draw = NULL;

    switch(event->card_location)
    {
        case EVENT_CARD_LOCATION_HAND:
        {
            draw = &(g_game_state.hand.cards[event->card_index]->draw);
            break;
        }
        case EVENT_CARD_LOCATION_PLAYED:
        {
            draw = &(g_game_state.played_hand.cards[event->card_index]->draw);
            break;
        }
        case EVENT_CARD_LOCATION_JOKER:
        {
            draw = &(g_game_state.jokers.jokers[event->card_index].draw);
            break;
        }
        default:
            return;
    }

    draw->x = lerp(draw->initial_x, draw->final_x, event->duration == 0 ? 0.0f : ((float)event->current_time / (float)event->duration));
    draw->y = lerp(draw->initial_y, draw->final_y, event->duration == 0 ? 0.0f : ((float)event->current_time / (float)event->duration));
}

// EVENT_ARRANGE_CARDS

void event_init_arrange_cards(int index)
{
    struct Event *event = &(g_events[index]);

    switch(event->card_location)
    {
        case EVENT_CARD_LOCATION_HAND:
        {
            game_set_card_hand_initial_positions();
            game_set_card_hand_final_positions();
            break;
        }
        case EVENT_CARD_LOCATION_PLAYED:
        {
            game_set_card_played_hand_final_position();
            break;
        }
        case EVENT_CARD_LOCATION_JOKER:
        {
            game_set_initial_final_joker_position();
            break;
        }
        case EVENT_CARD_LOCATION_CONSUMABLES:
        {
            game_set_initial_final_consumable_position();
            break;
        }
        case EVENT_CARD_LOCATION_BOOSTER_ITEMS:
        {
            break;
        }
    }
}

void event_func_arrange_cards(int index)
{
    struct Event *event = &(g_events[index]);

    switch(event->card_location)
    {
        case EVENT_CARD_LOCATION_HAND:
        {
            for(int i = 0; i < g_game_state.hand.card_count; i++)
            {
                struct Card *card = g_game_state.hand.cards[i];
                card->draw.x = lerp(card->draw.initial_x, card->draw.final_x, event->duration == 0 ? 0.0f : ((float)event->current_time / (float)event->duration));
                card->draw.y = lerp(card->draw.initial_y, card->draw.final_y, event->duration == 0 ? 0.0f : ((float)event->current_time / (float)event->duration));
            }
            break;
        }
        case EVENT_CARD_LOCATION_PLAYED:
        {
            for(int i = 0; i < g_game_state.played_hand.card_count; i++)
            {
                struct Card *card = g_game_state.played_hand.cards[i];
                card->draw.x = lerp(card->draw.initial_x, card->draw.final_x, event->duration == 0 ? 0.0f : ((float)event->current_time / (float)event->duration));
                card->draw.y = lerp(card->draw.initial_y, card->draw.final_y, event->duration == 0 ? 0.0f : ((float)event->current_time / (float)event->duration));
            }
            break;
        }
        case EVENT_CARD_LOCATION_JOKER:
        {
            for(int i = 0; i < g_game_state.jokers.joker_count; i++)
            {
                struct Joker *joker = &(g_game_state.jokers.jokers[i]);
                joker->draw.x = lerp(joker->draw.initial_x, joker->draw.final_x, event->duration == 0 ? 0.0f : ((float)event->current_time / (float)event->duration));
                joker->draw.y = lerp(joker->draw.initial_y, joker->draw.final_y, event->duration == 0 ? 0.0f : ((float)event->current_time / (float)event->duration));
            }
            break;
        }
        case EVENT_CARD_LOCATION_CONSUMABLES:
        {
            for(int i = 0; i < g_game_state.consumables.item_count; i++)
            {
                struct DrawObject *draw = game_util_get_consumable_draw(&g_game_state.consumables.items[i]);
                draw->x = lerp(draw->initial_x, draw->final_x, event->duration == 0 ? 0.0f : ((float)event->current_time / (float)event->duration));
                draw->y = lerp(draw->initial_y, draw->final_y, event->duration == 0 ? 0.0f : ((float)event->current_time / (float)event->duration));
            }
            break;
        }
        case EVENT_CARD_LOCATION_BOOSTER_ITEMS:
        {
            for(int i = 0; i < g_game_state.shop.booster_item_count; i++)
            {
                struct DrawObject *draw = &(g_game_state.shop.booster_items[i].info.card.draw);
                draw->x = lerp(draw->initial_x, draw->final_x, event->duration == 0 ? 0.0f : ((float)event->current_time / (float)event->duration));
                draw->y = lerp(draw->initial_y, draw->final_y, event->duration == 0 ? 0.0f : ((float)event->current_time / (float)event->duration));
            }
            break;
        }
    }
}

// EVENT_SCORE_NUMBER

// Chips and mult popups climb in pitch through a hand, like the real game's escalating scoring cue.
#define SCORE_PITCH_BASE    0.8f
#define SCORE_PITCH_STEP    0.04f
#define SCORE_PITCH_STEPS   20

static int g_score_sound_step = 0;

void event_reset_score_sounds()
{
    g_score_sound_step = 0;
}

static void event_play_score_sound(int number_type)
{
    float pitch = SCORE_PITCH_BASE + SCORE_PITCH_STEP * MIN(g_score_sound_step, SCORE_PITCH_STEPS);
    switch (number_type)
    {
        case SCORE_NUMBER_ADD_CHIPS:
            audio_play_sfx(SFX_CHIPS1, pitch);
            g_score_sound_step++;
            break;
        case SCORE_NUMBER_ADD_MULT:
            audio_play_sfx(SFX_MULTHIT1, pitch);
            g_score_sound_step++;
            break;
        case SCORE_NUMBER_MULT_MULT:
            audio_play_sfx(SFX_MULTHIT2, pitch);
            g_score_sound_step++;
            break;
        case SCORE_NUMBER_ADD_MONEY:
            audio_play_sfx(SFX_COIN1, 1.0f);
            break;
        case SCORE_NUMBER_AGAIN:
            audio_play_sfx(SFX_GENERIC1, 1.0f);
            break;
    }
}

double g_current_quad_angle = 0.0;

void event_init_show_number(int index)
{
    struct Event *event = &(g_events[index]);

    struct Card *card = NULL;
    bool fixed = false;
    float fx = 0.0f, fy = 0.0f;

    switch(event->card_location)
    {
        case EVENT_CARD_LOCATION_HAND:
        {
            card = g_game_state.hand.cards[event->card_index];
            break;
        }
        case EVENT_CARD_LOCATION_PLAYED:
        {
            card = g_game_state.played_hand.cards[event->card_index];
            break;
        }
        case EVENT_CARD_LOCATION_JOKER:
        {
            // copy the position: the joker may be removed before the popup ends
            if (event->card_index >= 0 && event->card_index < g_game_state.jokers.joker_count)
            {
                struct Joker *joker = &g_game_state.jokers.jokers[event->card_index];
                fixed = true;
                fx = joker->draw.x + CARD_WIDTH / 2.0f;
                fy = joker->draw.y + CARD_HEIGHT + 10.0f;
            }
            break;
        }
        case EVENT_CARD_LOCATION_CONSUMABLES:
        {
            // the slot may not exist yet (Purple Seal creates the Tarot after the popup): fall back to the consumables box
            fixed = true;
            if (event->card_index >= 0 && event->card_index < g_game_state.consumables.item_count)
            {
                struct DrawObject *cd = game_util_get_consumable_draw(&g_game_state.consumables.items[event->card_index]);
                fx = cd->x + CARD_WIDTH / 2.0f;
                fy = cd->y + CARD_HEIGHT + 10.0f;
            }
            else
            {
                fx = DRAW_CONSUMABLES_X + DRAW_CONSUMABLES_WIDTH / 2.0f;
                fy = DRAW_CONSUMABLES_y + CARD_HEIGHT + 10.0f;
            }
            break;
        }
    }

    event_play_score_sound(event->sub_type);

    static int next_popup = 0;
    event->popup = next_popup;
    next_popup = (next_popup + 1) % SCORE_POPUP_COUNT;
    __typeof__(g_game_state.score_number[0]) *sn = &g_game_state.score_number[event->popup];

    sn->show_score_number = true;
    sn->score_number_type = event->sub_type;
    sn->card = card;
    sn->fixed = fixed;
    sn->x = fx;
    sn->y = fy;
    char number_str[24];   // formatted scores; "+%s" must fit in the 32-byte popup
    if (event->text[0] != '\0')
    {
        snprintf(sn->text, sizeof(sn->text), "%s", event->text);
    }
    else switch(event->sub_type)
    {
        case SCORE_NUMBER_ADD_CHIPS:
            format_score(event->number, number_str, sizeof(number_str));
            snprintf(sn->text, sizeof(sn->text), "+%s", number_str);
            break;
        case SCORE_NUMBER_ADD_MULT:
            format_score(event->number, number_str, sizeof(number_str));
            snprintf(sn->text, sizeof(sn->text), "+%s MULT", number_str);
            break;
        case SCORE_NUMBER_MULT_MULT:
            snprintf(sn->text, sizeof(sn->text), "x%g MULT", event->number);
            break;
        case SCORE_NUMBER_ADD_MONEY:
            snprintf(sn->text, sizeof(sn->text), "$%g", event->number);
            break;
        case SCORE_NUMBER_AGAIN:
            strcpy(sn->text, "AGAIN");
            break;
    }
    sn->back_quad_scale = 0.0;
    g_current_quad_angle += 0.1;
    sn->back_quad_angle = g_current_quad_angle;
}

void event_func_show_number(int index)
{
    struct Event *event = &(g_events[index]);
    __typeof__(g_game_state.score_number[0]) *sn = &g_game_state.score_number[event->popup];

    if (event->duration == event->current_time)
    {
        sn->show_score_number = false;
    }
    else
    {
        sn->show_score_number = true;
    }

    sn->text_scale = lerp4(0.0, 1.5, event->duration == 0 ? 0.0f : ((float)event->current_time / ((float)event->duration / 4.0f)), -2.0f);
    sn->back_quad_scale = lerp4(0.0, 2.0, event->duration == 0 ? 0.0f : ((float)event->current_time / ((float)event->duration / 2.0f)), -2.0f);
    sn->back_quad_angle = lerp4(g_current_quad_angle, g_current_quad_angle + 0.2, event->duration == 0 ? 0.0f : ((float)event->current_time / ((float)event->duration / 2.0f)), -2.0f);
}

// EVENT_SHAKE

void event_init_shake(int index)
{
    struct Event *event = &(g_events[index]);

    event->draw->angle = 0.0f;
}

void event_func_shake(int index)
{
    struct Event *event = &(g_events[index]);

    float shake_amount = 0.5f * sinf(10.0f * (float)event->current_time);

    float dampening_factor = 1.0f - ((float)event->current_time / (float)event->duration);
    if (dampening_factor < 0.0f) {
        dampening_factor = 0.0f;
    }

    event->draw->angle += shake_amount;
    event->draw->angle *= dampening_factor;
}

// EVENT_POP

void event_init_pop(int index)
{
    struct Event *event = &(g_events[index]);

    event->draw->scale = 1.0f;
}

void event_func_pop(int index)
{
    struct Event *event = &(g_events[index]);

    float frequency = 10.0f;
    float damping_ratio = 1.0f;

    float progress = (float)event->current_time / (float)event->duration;

    event->draw->scale = 1.0f + 0.5f * powf(2.0f, -10.0f * progress * damping_ratio) * sinf(frequency * M_PI * progress);
}

static bool popup_boxes_overlap(float ax, float ay, float aw, float ah,
                                float bx, float by, float bw, float bh, float gap)
{
    return fabsf(ax - bx) < (aw + bw) * 0.5f + gap &&
           fabsf(ay - by) < (ah + bh) * 0.5f + gap;
}

void popup_layout_boxes(float *x, float *y, const float *w, const float *h, int count,
                        float min_x, float max_x, float min_y, float max_y, float gap)
{
    for (int i = 0; i < count; i++)
    {
        float half_w = w[i] * 0.5f;
        float half_h = h[i] * 0.5f;
        x[i] = CLAMP(x[i], min_x + half_w, max_x - half_w);
        y[i] = CLAMP(y[i], min_y + half_h, max_y - half_h);

        bool overlaps = false;
        for (int j = 0; j < i; j++)
        {
            if (popup_boxes_overlap(x[i], y[i], w[i], h[i], x[j], y[j], w[j], h[j], gap))
            {
                overlaps = true;
                break;
            }
        }
        if (!overlaps) continue;

        float orig_y = y[i];
        float best_y = orig_y;
        float best_dist = 1e9f;
        bool found = false;

        // Try placing just below or just above each previously placed box
        for (int j = 0; j < i; j++)
        {
            float candidates[2] = {
                y[j] + (h[j] + h[i]) * 0.5f + gap,
                y[j] - (h[j] + h[i]) * 0.5f - gap
            };
            for (int c = 0; c < 2; c++)
            {
                float cy = candidates[c];
                if (cy < min_y + half_h || cy > max_y - half_h) continue;
                bool ok = true;
                for (int k = 0; k < i; k++)
                {
                    if (popup_boxes_overlap(x[i], cy, w[i], h[i], x[k], y[k], w[k], h[k], gap))
                    {
                        ok = false;
                        break;
                    }
                }
                if (ok)
                {
                    float d = fabsf(cy - orig_y);
                    if (!found || d < best_dist)
                    {
                        best_dist = d;
                        best_y = cy;
                        found = true;
                    }
                }
            }
        }
        if (found)
        {
            y[i] = best_y;
        }
    }
}

// EVENT_INTERPOLATE_VALUE

void event_init_interpolate_value(int index)
{
    struct Event *event = &(g_events[index]);

    *(event->value_pointer) = event->start_value;
}

void event_func_interpolate_value(int index)
{
    struct Event *event = &(g_events[index]);

    *(event->value_pointer) = lerp(event->start_value, event->end_value, event->duration == 0 ? 0.0f : ((float)event->current_time / (float)event->duration));
}
