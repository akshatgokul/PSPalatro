#include "global.h"

void game_input_update_joker(bool no_input)
{
    if (!no_input)
    {
        if (g_game_state.moving_card && g_game_state.reorder_zone == EVENT_CARD_LOCATION_JOKER)
        {
            if (input_was_button_pressed(INPUT_BUTTON_RIGHT))
            {
                game_reorder_step(1);
            }
            else if (input_was_button_pressed(INPUT_BUTTON_LEFT))
            {
                game_reorder_step(-1);
            }
            else if (input_was_button_pressed(INPUT_BUTTON_CROSS))
            {
                game_reorder_confirm();
            }
            else if (input_was_button_pressed(INPUT_BUTTON_CIRCLE))
            {
                game_reorder_cancel();
            }
            return;
        }

        if (input_was_button_pressed(INPUT_BUTTON_CROSS))
        {
            if (g_game_state.jokers.joker_count > 1)
            {
                game_reorder_begin(EVENT_CARD_LOCATION_JOKER, g_game_state.highlighted_item);
            }
            return;
        }

        if (input_was_button_pressed(INPUT_BUTTON_RIGHT))
        {
            if (g_game_state.highlighted_item < g_game_state.jokers.joker_count - 1)
            {
                g_game_state.highlighted_item++;
            }
            else
            {
                if (g_game_state.consumables.item_count > 0)
                {
                    g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
                    g_game_state.highlighted_item = 0;
                }
            }
        }
        else if (input_was_button_pressed(INPUT_BUTTON_LEFT))
        {
            if (g_game_state.highlighted_item > 0)
            {
                g_game_state.highlighted_item--;
            }
        }

        if (input_was_button_pressed(INPUT_BUTTON_LEFT_TRIGGER))
        {
            game_sell_joker();
        }

        if (input_was_button_pressed(INPUT_BUTTON_DOWN))
        {
            if (g_game_state.stage == GAME_STAGE_INGAME && g_game_state.sub_stage == GAME_SUBSTAGE_INGAME_PICK_HAND)
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
                g_game_state.highlighted_item = 0;
            }
            else if (g_game_state.stage == GAME_STAGE_BLINDS)
            {
                g_game_state.highlighted_item = 0;
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
            }
            else if (g_game_state.stage == GAME_STAGE_SHOP && g_game_state.sub_stage == GAME_SUBSTAGE_SHOP_MAIN)
            {
                g_game_state.highlighted_item = 0;
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
            }
            else if (g_game_state.stage == GAME_STAGE_SHOP && g_game_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND)
            {
                g_game_state.highlighted_item = 0;
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
            }
            else if (g_game_state.stage == GAME_STAGE_SHOP && g_game_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND)
            {
                g_game_state.highlighted_item = game_util_get_first_shop_booster_item_index();
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
            }
        }
    }
}

void game_input_update_consumables(bool no_input)
{
    if (!no_input)
    {
        if (g_game_state.moving_card && g_game_state.reorder_zone == EVENT_CARD_LOCATION_CONSUMABLES)
        {
            if (input_was_button_pressed(INPUT_BUTTON_RIGHT))
            {
                game_reorder_step(1);
            }
            else if (input_was_button_pressed(INPUT_BUTTON_LEFT))
            {
                game_reorder_step(-1);
            }
            else if (input_was_button_pressed(INPUT_BUTTON_CROSS))
            {
                game_reorder_confirm();
            }
            else if (input_was_button_pressed(INPUT_BUTTON_CIRCLE))
            {
                game_reorder_cancel();
            }
            return;
        }

        if (input_was_button_pressed(INPUT_BUTTON_CROSS))
        {
            if (g_game_state.consumables.item_count > 1)
            {
                game_reorder_begin(EVENT_CARD_LOCATION_CONSUMABLES, g_game_state.highlighted_item);
            }
            return;
        }

        if (input_was_button_pressed(INPUT_BUTTON_RIGHT))
        {
            if (g_game_state.highlighted_item < g_game_state.consumables.item_count - 1)
            {
                g_game_state.highlighted_item++;
            }
        }
        else if (input_was_button_pressed(INPUT_BUTTON_LEFT))
        {
            if (g_game_state.highlighted_item > 0)
            {
                g_game_state.highlighted_item--;
            }
            else
            {
                if (g_game_state.jokers.joker_count > 0)
                {
                    g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_JOKERS;
                    g_game_state.highlighted_item = g_game_state.jokers.joker_count - 1;
                }
            }
        }

        if (input_was_button_pressed(INPUT_BUTTON_LEFT_TRIGGER))
        {
            game_sell_consumable();
        }
        else if (input_was_button_pressed(INPUT_BUTTON_RIGHT_TRIGGER))
        {
            game_use_consumable();
        }

        if (input_was_button_pressed(INPUT_BUTTON_DOWN))
        {
            if (g_game_state.stage == GAME_STAGE_INGAME && g_game_state.sub_stage == GAME_SUBSTAGE_INGAME_PICK_HAND)
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
                g_game_state.highlighted_item = 0;
            }
            else if (g_game_state.stage == GAME_STAGE_BLINDS)
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
            }
            else if (g_game_state.stage == GAME_STAGE_SHOP && g_game_state.sub_stage == GAME_SUBSTAGE_SHOP_MAIN)
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
            }
        }
    }
}

void game_input_update_hand(bool no_input)
{
    if (!no_input)
    {
        g_game_state.show_highlighted_card = true;

        if (g_game_state.moving_card && g_game_state.reorder_zone == EVENT_CARD_LOCATION_HAND)
        {
            if (input_was_button_pressed(INPUT_BUTTON_RIGHT))
            {
                game_reorder_step(1);
            }
            else if (input_was_button_pressed(INPUT_BUTTON_LEFT))
            {
                game_reorder_step(-1);
            }
            // releasing Cross drops a hold-Cross drag; a press drops an R pick-up
            else if (input_was_button_pressed(INPUT_BUTTON_CROSS) || input_was_button_released(INPUT_BUTTON_CROSS) ||
                     input_was_button_pressed(INPUT_BUTTON_RIGHT_TRIGGER))
            {
                game_reorder_confirm();
            }
            // on release, so the Circle release cannot reach "deselect all" below once the pick-up is over
            else if (input_was_button_released(INPUT_BUTTON_CIRCLE))
            {
                game_reorder_cancel();
            }
            return;
        }

        if (input_was_button_pressed(INPUT_BUTTON_RIGHT_TRIGGER))
        {
            if (g_game_state.hand.card_count > 1)
            {
                game_reorder_begin(EVENT_CARD_LOCATION_HAND, g_game_state.highlighted_item);
            }
            return;
        }

        if (input_was_button_pressed(INPUT_BUTTON_RIGHT))
        {
            if (g_game_state.highlighted_item < g_game_state.hand.card_count - 1)
            {
                if (input_is_button_down(INPUT_BUTTON_CROSS))
                {
                    g_game_state.cross_pressed = false;
                    if (game_reorder_begin(EVENT_CARD_LOCATION_HAND, g_game_state.highlighted_item))
                    {
                        game_reorder_step(1);
                    }
                }
                else
                {
                    g_game_state.highlighted_item++;
                }

                event_add_interpolate_value(&(g_game_state.hand.cards[g_game_state.highlighted_item]->draw.white_factor), 1.0f, 0.0f, 20);
            }
            else
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK;
            }
        }
        else if (input_was_button_pressed(INPUT_BUTTON_LEFT))
        {
            if (g_game_state.highlighted_item > 0)
            {
                if (input_is_button_down(INPUT_BUTTON_CROSS))
                {
                    g_game_state.cross_pressed = false;
                    if (game_reorder_begin(EVENT_CARD_LOCATION_HAND, g_game_state.highlighted_item))
                    {
                        game_reorder_step(-1);
                    }
                }
                else
                {
                    g_game_state.highlighted_item--;
                }

                event_add_interpolate_value(&(g_game_state.hand.cards[g_game_state.highlighted_item]->draw.white_factor), 1.0f, 0.0f, 20);
            }
            else
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_RUN_INFO;
            }
        }

        if (input_was_button_pressed(INPUT_BUTTON_CROSS))
        {
            g_game_state.cross_pressed = true;
        }

        if (input_was_button_released(INPUT_BUTTON_CROSS) && g_game_state.cross_pressed)
        {
            g_game_state.cross_pressed = false;
            if (!g_game_state.moving_card)
            {
                struct Card *hl = g_game_state.hand.cards[g_game_state.highlighted_item];
                if ((hl->selected && !hl->forced_selection) ||
                    (!hl->selected && g_game_state.selected_cards_count < 5))
                {
                    hl->selected = !hl->selected;
                    audio_play_sfx(hl->selected ? SFX_CARD_SELECT : SFX_CARD_DESELECT, 1.0f);
                    if (hl->selected)
                    {
                        g_game_state.selected_cards_count++;
                    }
                    else
                    {
                        g_game_state.selected_cards_count--;
                    }

                    struct Card *cards[5];

                    int current_card = 0;
                    for (int i = 0; i < g_game_state.hand.card_count; i++)
                    {
                        if (g_game_state.hand.cards[i]->selected)
                        {
                            cards[current_card++] = g_game_state.hand.cards[i];
                        }
                    }

                    int scoring_cards[5];
                    int scoring_cards_count = 0;

                    g_game_state.current_poker_hand = game_get_selected_poker_hand(cards, g_game_state.selected_cards_count, scoring_cards, &scoring_cards_count);
                    if (g_game_state.current_poker_hand == GAME_POKER_HAND_NONE)
                    {
                        g_game_state.current_base_chips = 0;
                        g_game_state.current_base_mult = 0;
                    }
                    else
                    {
                        g_game_state.current_base_chips = g_game_state.poker_hand_base_chips[g_game_state.current_poker_hand];
                        g_game_state.current_base_mult = g_game_state.poker_hand_base_mult[g_game_state.current_poker_hand];
                    }
                }

                game_set_card_hand_positions();
            }
        }
        else if (input_was_button_released(INPUT_BUTTON_TRIANGLE))
        {
            if (g_game_state.stage == GAME_STAGE_INGAME)
            {
                game_discard_selected_cards();
            }
            else if (g_game_state.stage == GAME_STAGE_SHOP && g_game_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND)
            {
                game_finish_booster_pack();
            }
        }
        else if (input_was_button_released(INPUT_BUTTON_SQUARE))
        {
            if (g_game_state.stage == GAME_STAGE_INGAME)
            {
                if (g_game_state.selected_cards_count > 0 && g_game_state.current_hands > 0)
                {
                    g_game_state.highlighted_item = 0;
                    automated_event_set(AUTOMATED_EVENT_SCORE, 0);
                    g_game_state.current_hands--;
                }
            }
        }
        else if (input_was_button_released(INPUT_BUTTON_CIRCLE))
        {
            struct Card *cards[5];
            int sel = 0;
            for (int i = 0; i < g_game_state.hand.card_count; i++)
            {
                if (!g_game_state.hand.cards[i]->forced_selection)
                {
                    g_game_state.hand.cards[i]->selected = false;
                }
                else if (g_game_state.hand.cards[i]->selected && sel < 5)
                {
                    cards[sel++] = g_game_state.hand.cards[i];
                }
            }
            g_game_state.selected_cards_count = sel;
            if (sel == 0)
            {
                g_game_state.current_poker_hand = GAME_POKER_HAND_NONE;
                g_game_state.current_base_chips = 0;
                g_game_state.current_base_mult = 0;
            }
            else
            {
                int scoring_cards[5];
                int scoring_cards_count = 0;
                g_game_state.current_poker_hand = game_get_selected_poker_hand(cards, sel, scoring_cards, &scoring_cards_count);
                g_game_state.current_base_chips = g_game_state.poker_hand_base_chips[g_game_state.current_poker_hand];
                g_game_state.current_base_mult = g_game_state.poker_hand_base_mult[g_game_state.current_poker_hand];
            }
            game_set_card_hand_positions();
        }

        if (input_was_button_pressed(INPUT_BUTTON_UP))
        {
            if (g_game_state.jokers.joker_count > 0)
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_JOKERS;
                g_game_state.highlighted_item = 0;
            }
            else if (g_game_state.consumables.item_count > 0)
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
                g_game_state.highlighted_item = 0;
            }
        }
        else if (input_was_button_pressed(INPUT_BUTTON_DOWN))
        {
            if (g_game_state.stage == GAME_STAGE_INGAME)
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SORT_HAND_RANK;
                g_game_state.highlighted_item = 0;
            }
            else if(g_game_state.stage == GAME_STAGE_SHOP && g_game_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND)
            {
                g_game_state.highlighted_item = game_util_get_first_shop_booster_item_index();
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
            }
        }
    }
    else
    {
        g_game_state.show_highlighted_card = false;
    }
}

void game_input_update_blind(bool no_input)
{
    if (!no_input)
    {
        if (input_was_button_pressed(INPUT_BUTTON_CROSS))
        {
            // Start Blind
            audio_play_sfx(SFX_BUTTON, 1.0f);
            automated_event_push(AUTOMATED_EVENT_SELECT_BLIND, 0);
        }
        else if (input_was_button_pressed(INPUT_BUTTON_SQUARE))
        {
            // Director's Cut / Retcon: Reroll Boss Blind ($10)
            game_reroll_boss_blind();
        }
        else if (input_was_button_pressed(INPUT_BUTTON_TRIANGLE))
        {
            // Skip Small/Big Blind for its Tag
            game_skip_blind();
        }

        if (input_was_button_pressed(INPUT_BUTTON_UP))
        {
            if (g_game_state.jokers.joker_count > 0)
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_JOKERS;
                g_game_state.highlighted_item = 0;
            }
            else if (g_game_state.consumables.item_count > 0)
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
                g_game_state.highlighted_item = 0;
            }
        }

        if (input_was_button_pressed(INPUT_BUTTON_RIGHT))
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK;
        }
        else if (input_was_button_pressed(INPUT_BUTTON_LEFT))
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_RUN_INFO;
        }
    }
}

void game_input_update_cash_out(bool no_input)
{
    if (!no_input)
    {
        if (input_was_button_pressed(INPUT_BUTTON_CROSS))
        {
            audio_play_sfx(SFX_COIN2, 1.0f);
            g_game_state.wealth += g_game_state.cash_out_value;

            game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
        }
    }
}

void game_input_update_sort_rank(bool no_input)
{
    if (!no_input)
    {
        if (input_was_button_pressed(INPUT_BUTTON_CROSS))
        {
            g_game_state.sort_criteria = SORT_CRITERIA_RANK;
            automated_event_set(AUTOMATED_EVENT_SORT_HAND, 0);
        }
        else if (input_was_button_pressed(INPUT_BUTTON_RIGHT))
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SORT_HAND_SUIT;
        }
        else if (input_was_button_pressed(INPUT_BUTTON_UP))
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
        }
        else if (input_was_button_pressed(INPUT_BUTTON_LEFT))
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND_PLAY;
        }
    }
}

void game_input_update_sort_suit(bool no_input)
{
    if (!no_input)
    {
        if (input_was_button_pressed(INPUT_BUTTON_CROSS))
        {
            g_game_state.sort_criteria = SORT_CRITERIA_SUIT;
            automated_event_set(AUTOMATED_EVENT_SORT_HAND, 0);
        }
        else if (input_was_button_pressed(INPUT_BUTTON_LEFT))
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SORT_HAND_RANK;
        }
        else if (input_was_button_pressed(INPUT_BUTTON_UP))
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
        }
        else if (input_was_button_pressed(INPUT_BUTTON_RIGHT))
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND_DISCARD;
        }
    }
}

void game_input_update_shop_next_round(bool no_input)
{
    if (!no_input)
    {
        if (input_was_button_pressed(INPUT_BUTTON_CROSS))
        {
            game_go_to_stage(GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT);
        }

        if (input_was_button_pressed(INPUT_BUTTON_DOWN))
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_REROLL;
        }
        else if (input_was_button_pressed(INPUT_BUTTON_UP))
        {
            if (g_game_state.jokers.joker_count > 0)
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_JOKERS;
            }
            else if (g_game_state.consumables.item_count > 0)
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
            }
        }
        else if (input_was_button_pressed(INPUT_BUTTON_RIGHT))
        {
            if (g_game_state.shop.item_count > 0)
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;
                g_game_state.highlighted_item = game_util_get_first_shop_single_index();
            }
            else
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK;
            }
        }
        else if (input_was_button_pressed(INPUT_BUTTON_LEFT))
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_RUN_INFO;
        }
    }
}

void game_input_update_shop_reroll(bool no_input)
{
    if (!no_input)
    {
        if (input_was_button_pressed(INPUT_BUTTON_UP))
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
        }
        else if (input_was_button_pressed(INPUT_BUTTON_DOWN))
        {
            if (g_game_state.shop.voucher_count > 0)
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_VOUCHERS;
                g_game_state.highlighted_item = game_util_get_first_shop_voucher_index();
            }
            else if (g_game_state.shop.booster_count > 0)
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_BOOSTERS;
                g_game_state.highlighted_item = game_util_get_first_shop_booster_index();
            }
        }
        else if (input_was_button_pressed(INPUT_BUTTON_RIGHT) && g_game_state.shop.item_count > 0)
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;
            g_game_state.highlighted_item = game_util_get_first_shop_single_index();
        }
        else if (input_was_button_pressed(INPUT_BUTTON_LEFT))
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_RUN_INFO;
        }

        if (input_was_button_pressed(INPUT_BUTTON_CROSS))
        {
            game_shop_reroll();
        }
    }
}

void game_input_update_shop_singles(bool no_input)
{
    if (!no_input)
    {
        if (input_was_button_pressed(INPUT_BUTTON_UP))
        {
            if (g_game_state.jokers.joker_count > 0)
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_JOKERS;
                g_game_state.highlighted_item = 0;
            }
            else if (g_game_state.consumables.item_count > 0)
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
                g_game_state.highlighted_item = 0;
            }
        }
        else if (input_was_button_pressed(INPUT_BUTTON_DOWN))
        {
            if (g_game_state.shop.voucher_count > 0)
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_VOUCHERS;
                g_game_state.highlighted_item = game_util_get_first_shop_voucher_index();
            }
            else if (g_game_state.shop.booster_count > 0)
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_BOOSTERS;
                g_game_state.highlighted_item = game_util_get_first_shop_booster_index();
            }
        }
        else if (input_was_button_pressed(INPUT_BUTTON_RIGHT))
        {
            if (g_game_state.highlighted_item < g_game_state.shop.total_items - 1)
            {
                do
                {
                    g_game_state.highlighted_item++;
                } while (!g_game_state.shop.items[g_game_state.highlighted_item].available && g_game_state.highlighted_item < g_game_state.shop.total_items - 1);

                if (!g_game_state.shop.items[g_game_state.highlighted_item].available)
                {
                    g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK;
                }
            }
            else
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK;
            }
        }
        else if (input_was_button_pressed(INPUT_BUTTON_LEFT))
        {
            if (g_game_state.highlighted_item > 0)
            {
                do
                {
                    g_game_state.highlighted_item--;
                } while (!g_game_state.shop.items[g_game_state.highlighted_item].available && g_game_state.highlighted_item > 0);

                if (!g_game_state.shop.items[g_game_state.highlighted_item].available)
                {
                    g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
                }
            }
            else
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
            }
        }

        if (input_was_button_pressed(INPUT_BUTTON_RIGHT_TRIGGER))
        {
            game_shop_buy_highlighted_item(false);
        }

        if (input_was_button_pressed(INPUT_BUTTON_LEFT_TRIGGER))
        {
            game_shop_buy_highlighted_item(true);
        }
    }
}

void game_input_update_shop_boosters(bool no_input)
{
    if (!no_input)
    {
        if (input_was_button_pressed(INPUT_BUTTON_UP))
        {
            if (g_game_state.shop.item_count > 0)
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;
                g_game_state.highlighted_item = game_util_get_first_shop_item_index();
            }
            else
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
                g_game_state.highlighted_item = 0;
            }
        }
        else if (input_was_button_pressed(INPUT_BUTTON_RIGHT))
        {
            if (g_game_state.highlighted_item < g_game_state.shop.total_boosters - 1)
            {
                int last_hightlighted_item = g_game_state.highlighted_item;
                do
                {
                    g_game_state.highlighted_item++;
                } while (!g_game_state.shop.boosters[g_game_state.highlighted_item].available && g_game_state.highlighted_item < g_game_state.shop.total_boosters - 1);

                if (!g_game_state.shop.boosters[g_game_state.highlighted_item].available)
                {
                    g_game_state.highlighted_item = last_hightlighted_item;
                    g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK;
                }
            }
            else
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK;
            }
        }
        else if (input_was_button_pressed(INPUT_BUTTON_LEFT))
        {
            if (g_game_state.highlighted_item > 0)
            {
                int last_hightlighted_item = g_game_state.highlighted_item;
                do
                {
                    g_game_state.highlighted_item--;
                } while (!g_game_state.shop.boosters[g_game_state.highlighted_item].available && g_game_state.highlighted_item > 0);

                if (!g_game_state.shop.boosters[g_game_state.highlighted_item].available)
                {
                    g_game_state.highlighted_item = last_hightlighted_item;
                    g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_RUN_INFO;
                }
            }
            else
            {
                if (g_game_state.shop.voucher_count > 0)
                {
                    g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_VOUCHERS;
                    g_game_state.highlighted_item = game_util_get_first_shop_voucher_index();
                }
                else
                {
                    g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_RUN_INFO;
                }
            }
        }

        if (input_was_button_pressed(INPUT_BUTTON_RIGHT_TRIGGER))
        {
            game_buy_booster();
        }
    }
}

void game_input_update_shop_vouchers(bool no_input)
{
    if (no_input) return;

    if (input_was_button_pressed(INPUT_BUTTON_UP))
    {
        g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_REROLL;
        g_game_state.highlighted_item = 0;
    }
    else if (input_was_button_pressed(INPUT_BUTTON_RIGHT))
    {
        int next = -1;
        for (int i = g_game_state.highlighted_item + 1; i < g_game_state.shop.total_vouchers; i++)
        {
            if (g_game_state.shop.vouchers[i].available) { next = i; break; }
        }
        if (next >= 0)
        {
            g_game_state.highlighted_item = next;
        }
        else if (g_game_state.shop.booster_count > 0)
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_BOOSTERS;
            g_game_state.highlighted_item = game_util_get_first_shop_booster_index();
        }
        else
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK;
        }
    }
    else if (input_was_button_pressed(INPUT_BUTTON_LEFT))
    {
        int prev = -1;
        for (int i = g_game_state.highlighted_item - 1; i >= 0; i--)
        {
            if (g_game_state.shop.vouchers[i].available) { prev = i; break; }
        }
        if (prev >= 0)
        {
            g_game_state.highlighted_item = prev;
        }
        else
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_RUN_INFO;
        }
    }

    if (input_was_button_pressed(INPUT_BUTTON_RIGHT_TRIGGER) ||
        input_was_button_pressed(INPUT_BUTTON_CROSS))
    {
        game_buy_voucher();
    }
}

void game_input_update_booster_items(bool no_input)
{
    if (no_input) return;

    if (input_was_button_pressed(INPUT_BUTTON_RIGHT))
    {
        if (g_game_state.highlighted_item < g_game_state.shop.booster_total_items - 1)
        {
            int last_hightlighted_item = g_game_state.highlighted_item;
            do
            {
                g_game_state.highlighted_item++;
            } while (!g_game_state.shop.booster_items[g_game_state.highlighted_item].available && g_game_state.highlighted_item < g_game_state.shop.booster_total_items - 1);

            if (!g_game_state.shop.booster_items[g_game_state.highlighted_item].available)
            {
                g_game_state.highlighted_item = last_hightlighted_item;
            }
        }
        else
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK;
        }
    }
    else if (input_was_button_pressed(INPUT_BUTTON_LEFT))
    {
        if (g_game_state.highlighted_item > 0)
        {
            int last_hightlighted_item = g_game_state.highlighted_item;
            do
            {
                g_game_state.highlighted_item--;
            } while (!g_game_state.shop.booster_items[g_game_state.highlighted_item].available && g_game_state.highlighted_item > 0);

            if (!g_game_state.shop.booster_items[g_game_state.highlighted_item].available)
            {
                g_game_state.highlighted_item = last_hightlighted_item;
            }
        }
        else
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_RUN_INFO;
        }
    }
    else if (input_was_button_pressed(INPUT_BUTTON_UP))
    {
        if (g_game_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND)
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
        }
        else
        {
            if (g_game_state.jokers.joker_count > 0)
            {
                g_game_state.highlighted_item = 0;
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_JOKERS;
            }
            else if (g_game_state.consumables.item_count > 0)
            {
                g_game_state.highlighted_item = 0;
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
            }
        }
    }

    if (input_was_button_pressed(INPUT_BUTTON_TRIANGLE))
    {
        game_finish_booster_pack();
    }

    if (input_was_button_pressed(INPUT_BUTTON_RIGHT_TRIGGER))
    {
        game_use_booster_item();
    }
}

void game_input_update_hand_play(bool no_input)
{
    if (no_input) return;

    if (input_was_button_pressed(INPUT_BUTTON_CROSS))
    {
        if (g_game_state.selected_cards_count > 0 && g_game_state.current_hands > 0)
        {
            g_game_state.highlighted_item = 0;
            automated_event_set(AUTOMATED_EVENT_SCORE, 0);
            g_game_state.current_hands--;
        }
    }
    else if (input_was_button_pressed(INPUT_BUTTON_RIGHT))
    {
        g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SORT_HAND_RANK;
    }
    else if (input_was_button_pressed(INPUT_BUTTON_UP))
    {
        g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
    }
    else if (input_was_button_pressed(INPUT_BUTTON_LEFT))
    {
        g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_RUN_INFO;
    }
}

void game_input_update_hand_discard(bool no_input)
{
    if (no_input) return;

    if (input_was_button_pressed(INPUT_BUTTON_CROSS))
    {
        game_discard_selected_cards();
    }
    else if (input_was_button_pressed(INPUT_BUTTON_LEFT))
    {
        g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SORT_HAND_SUIT;
    }
    else if (input_was_button_pressed(INPUT_BUTTON_RIGHT))
    {
        g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK;
    }
    else if (input_was_button_pressed(INPUT_BUTTON_UP))
    {
        g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
    }
}

void game_input_update_you_win_panel(bool no_input)
{
    if (no_input) return;

    if (input_was_button_pressed(INPUT_BUTTON_CROSS))
    {
        audio_play_sfx(SFX_BUTTON, 1.0f);
        menu_open_new_run();
    }
    else if (input_was_button_pressed(INPUT_BUTTON_CIRCLE))
    {
        // Endless Mode: carry on with the normal cash out, then ante 9+
        stake_begin_endless(&g_game_state);
        game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON);
        automated_event_set(AUTOMATED_EVENT_CASH_OUT, 0);
    }
}

void game_input_update_game_over_panel(bool no_input)
{
    if (no_input) return;

    if (input_was_button_pressed(INPUT_BUTTON_CROSS))
    {
        audio_play_sfx(SFX_BUTTON, 1.0f);
        menu_open_new_run();
    }
}

void game_input_update_deck(bool no_input)
{
    if (no_input) return;

    if (input_was_button_pressed(INPUT_BUTTON_CROSS))
    {
        game_go_to_stage(g_game_state.stage, GAME_SUBSTAGE_DECK_INFO);
    }

    if (input_was_button_pressed(INPUT_BUTTON_LEFT))
    {
        switch(g_game_state.stage)
        {
            case GAME_STAGE_BLINDS:
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
                break;
            }
            case GAME_STAGE_INGAME:
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
                break;
            }
            case GAME_STAGE_SHOP:
            {
                if (g_game_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND ||
                    g_game_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND)
                {
                    g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
                    g_game_state.highlighted_item = game_util_get_first_shop_booster_item_index();
                }
                else
                {
                    if (g_game_state.shop.booster_count > 0)
                    {
                        g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_BOOSTERS;
                        g_game_state.highlighted_item = game_util_get_first_shop_booster_index();
                    }
                    else if (g_game_state.shop.item_count > 0)
                    {
                        g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;
                        g_game_state.highlighted_item = game_util_get_first_shop_single_index();
                    }
                    else
                    {
                        g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
                    }
                }
            }
        }
    }
}

void game_input_update_deck_info_close(bool no_input)
{
    if (no_input) return;

    if (input_was_button_pressed(INPUT_BUTTON_CROSS))
    {
        game_go_back_to_previous_stage();
    }
    else if (input_was_button_pressed(INPUT_BUTTON_UP))
    {
        game_util_get_first_deck_info_card(&g_game_state.deck_info.current_card_x, &g_game_state.deck_info.current_card_y);
        if (g_game_state.deck_info.current_card_x > -1 && g_game_state.deck_info.current_card_y > -1)
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK_INFO_CARD;
            g_game_state.deck_info.current_card = *(g_game_state.deck_info.cards[g_game_state.deck_info.current_card_y][g_game_state.deck_info.current_card_x]);
            g_game_state.deck_info.current_card.draw = g_game_state.deck_info.draw[g_game_state.deck_info.current_card_y][g_game_state.deck_info.current_card_x];
        }
    }
}

void game_input_update_deck_info_card(bool no_input)
{
    if (no_input) return;

    if (input_was_button_pressed(INPUT_BUTTON_LEFT))
    {
        if (g_game_state.deck_info.current_card_x > 0)
        {
            g_game_state.deck_info.current_card_x--;
        }
        else
        {
            g_game_state.deck_info.current_card_x = g_game_state.deck_info.card_count[g_game_state.deck_info.current_card_y] - 1;
        }

        g_game_state.deck_info.current_card = *(g_game_state.deck_info.cards[g_game_state.deck_info.current_card_y][g_game_state.deck_info.current_card_x]);
        g_game_state.deck_info.current_card.draw = g_game_state.deck_info.draw[g_game_state.deck_info.current_card_y][g_game_state.deck_info.current_card_x];
    }
    else if (input_was_button_pressed(INPUT_BUTTON_RIGHT))
    {
        if (g_game_state.deck_info.current_card_x < g_game_state.deck_info.card_count[g_game_state.deck_info.current_card_y] - 1)
        {
            g_game_state.deck_info.current_card_x++;
        }
        else
        {
            g_game_state.deck_info.current_card_x = 0;
        }

        g_game_state.deck_info.current_card = *(g_game_state.deck_info.cards[g_game_state.deck_info.current_card_y][g_game_state.deck_info.current_card_x]);
        g_game_state.deck_info.current_card.draw = g_game_state.deck_info.draw[g_game_state.deck_info.current_card_y][g_game_state.deck_info.current_card_x];
    }
    else if (input_was_button_pressed(INPUT_BUTTON_UP))
    {
        int y = g_game_state.deck_info.current_card_y;
        do
        {
            g_game_state.deck_info.current_card_y--;
            if (g_game_state.deck_info.current_card_y < 0)
            {
                g_game_state.deck_info.current_card_y = 3;
            }
        } while (g_game_state.deck_info.card_count[g_game_state.deck_info.current_card_y] == 0);

        if (y != g_game_state.deck_info.current_card_y)
        {
            g_game_state.deck_info.current_card_x = MIN(g_game_state.deck_info.current_card_x, g_game_state.deck_info.card_count[g_game_state.deck_info.current_card_y] - 1);
            g_game_state.deck_info.current_card = *(g_game_state.deck_info.cards[g_game_state.deck_info.current_card_y][g_game_state.deck_info.current_card_x]);
            g_game_state.deck_info.current_card.draw = g_game_state.deck_info.draw[g_game_state.deck_info.current_card_y][g_game_state.deck_info.current_card_x];
        }
    }
    else if (input_was_button_pressed(INPUT_BUTTON_DOWN))
    {
        int y = g_game_state.deck_info.current_card_y;
        do
        {
            g_game_state.deck_info.current_card_y++;
            if (g_game_state.deck_info.current_card_y > 3)
            {
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK_INFO_CLOSE;
                return;
            }
        } while (g_game_state.deck_info.card_count[g_game_state.deck_info.current_card_y] == 0);

        if (y != g_game_state.deck_info.current_card_y)
        {
            g_game_state.deck_info.current_card_x = MIN(g_game_state.deck_info.current_card_x, g_game_state.deck_info.card_count[g_game_state.deck_info.current_card_y] - 1);
            g_game_state.deck_info.current_card = *(g_game_state.deck_info.cards[g_game_state.deck_info.current_card_y][g_game_state.deck_info.current_card_x]);
            g_game_state.deck_info.current_card.draw = g_game_state.deck_info.draw[g_game_state.deck_info.current_card_y][g_game_state.deck_info.current_card_x];
        }
    }
}

void game_input_update_deck_info(bool no_input)
{
    if (no_input) return;

    if (input_was_button_pressed(INPUT_BUTTON_LEFT_TRIGGER))
    {
        g_game_state.deck_info.partial = !g_game_state.deck_info.partial;
        game_draw_offscreen_deck_info();
    }
    else if (input_was_button_pressed(INPUT_BUTTON_RIGHT_TRIGGER))
    {
        g_game_state.deck_info.effective = !g_game_state.deck_info.effective;
    }
}

// L/R flip the run info tabs: 0 poker hands, 1 blinds, 2 vouchers
#define RUN_INFO_TAB_COUNT 3

static void game_input_run_info_tabs()
{
    int delta = input_was_button_pressed(INPUT_BUTTON_RIGHT_TRIGGER) - input_was_button_pressed(INPUT_BUTTON_LEFT_TRIGGER);
    if (delta == 0) return;
    g_run_info_tab = flow_wrap(g_run_info_tab, delta, RUN_INFO_TAB_COUNT);
    audio_play_sfx(SFX_HIGHLIGHT1, 1.0f);
}

void game_input_update_run_info(bool no_input)
{
    if (no_input) return;

    game_input_run_info_tabs();

    if (input_was_button_pressed(INPUT_BUTTON_CROSS))
    {
        game_go_to_stage(g_game_state.stage, GAME_SUBSTAGE_RUN_INFO);
    }
    else if (input_was_button_pressed(INPUT_BUTTON_RIGHT))
    {
        switch (g_game_state.stage)
        {
            case GAME_STAGE_BLINDS:
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
                break;
            case GAME_STAGE_SHOP:
                if (g_game_state.sub_stage == GAME_SUBSTAGE_SHOP_MAIN)
                {
                    if (g_game_state.shop.booster_count > 0)
                    {
                        g_game_state.highlighted_item = game_util_get_first_shop_booster_index();
                        g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_BOOSTERS;
                    }
                    else
                    {
                        g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
                    }
                }
                else
                {
                    g_game_state.highlighted_item = game_util_get_first_shop_booster_item_index();
                    g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
                }
                break;
            case GAME_STAGE_INGAME:
                g_game_state.highlighted_item = 0;
                g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
                break;
        }
    }
}

void game_input_update_run_info_close(bool no_input)
{
    if (no_input) return;

    game_input_run_info_tabs();

    if (input_was_button_pressed(INPUT_BUTTON_CROSS))
    {
        audio_play_sfx(SFX_BUTTON, 1.0f);
        game_go_back_to_previous_stage();
    }
}

void game_input_update(bool no_input)
{
    int zone = g_game_state.input_focused_zone;
    int highlighted = g_game_state.highlighted_item;

    switch(g_game_state.input_focused_zone)
    {
        case INPUT_FOCUSED_ZONE_HAND:
            game_input_update_hand(no_input);
            break;
        case INPUT_FOCUSED_ZONE_JOKERS:
            game_input_update_joker(no_input);
            break;
        case INPUT_FOCUSED_ZONE_BLIND:
            game_input_update_blind(no_input);
            break;
        case INPUT_FOCUSED_ZONE_CASH_OUT_PANEL:
            game_input_update_cash_out(no_input);
            break;
        case INPUT_FOCUSED_ZONE_SORT_HAND_RANK:
            game_input_update_sort_rank(no_input);
            break;
        case INPUT_FOCUSED_ZONE_SORT_HAND_SUIT:
            game_input_update_sort_suit(no_input);
            break;
        case INPUT_FOCUSED_ZONE_HAND_PLAY:
            game_input_update_hand_play(no_input);
            break;
        case INPUT_FOCUSED_ZONE_HAND_DISCARD:
            game_input_update_hand_discard(no_input);
            break;
        case INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND:
            game_input_update_shop_next_round(no_input);
            break;
        case INPUT_FOCUSED_ZONE_SHOP_REROLL:
            game_input_update_shop_reroll(no_input);
            break;
        case INPUT_FOCUSED_ZONE_SHOP_SINGLES:
            game_input_update_shop_singles(no_input);
            break;
        case INPUT_FOCUSED_ZONE_SHOP_BOOSTERS:
            game_input_update_shop_boosters(no_input);
            break;
        case INPUT_FOCUSED_ZONE_SHOP_VOUCHERS:
            game_input_update_shop_vouchers(no_input);
            break;
        case INPUT_FOCUSED_ZONE_CONSUMABLES:
            game_input_update_consumables(no_input);
            break;
        case INPUT_FOCUSED_ZONE_BOOSTER_ITEMS:
            game_input_update_booster_items(no_input);
            break;
        case INPUT_FOCUSED_ZONE_YOU_WIN_PANEL:
            game_input_update_you_win_panel(no_input);
            break;
        case INPUT_FOCUSED_ZONE_GAME_OVER_PANEL:
            game_input_update_game_over_panel(no_input);
            break;
        case INPUT_FOCUSED_ZONE_DECK:
            game_input_update_deck(no_input);
            break;
        case INPUT_FOCUSED_ZONE_DECK_INFO_CLOSE:
            game_input_update_deck_info_close(no_input);
            break;
        case INPUT_FOCUSED_ZONE_DECK_INFO_CARD:
            game_input_update_deck_info_card(no_input);
            break;
        case INPUT_FOCUSED_ZONE_RUN_INFO:
            game_input_update_run_info(no_input);
            break;
        case INPUT_FOCUSED_ZONE_RUN_INFO_CLOSE:
            game_input_update_run_info_close(no_input);
            break;
        default:
            break;
    }

    if (g_game_state.sub_stage == GAME_SUBSTAGE_DECK_INFO)
    {
        game_input_update_deck_info(no_input);
    }

    // hover cue: only when the d-pad itself moved the cursor, not when the game moved it
    bool dpad = input_was_button_pressed(INPUT_BUTTON_LEFT) || input_was_button_pressed(INPUT_BUTTON_RIGHT) ||
                input_was_button_pressed(INPUT_BUTTON_UP) || input_was_button_pressed(INPUT_BUTTON_DOWN);
    if (!no_input && dpad && (zone != g_game_state.input_focused_zone || highlighted != g_game_state.highlighted_item))
    {
        audio_play_sfx(SFX_HIGHLIGHT1, 1.0f);
    }
}
