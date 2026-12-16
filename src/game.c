#include "global.h"
#include "core/spectral.h"
#include "core/jokers.h"
#include "core/blinds.h"

struct Settings g_settings = {
    "Balatro.exe",
    "PSPALATRO",
    8,
    4,
    3,
    4,
    5,
    2,
    2,
    2,
    false,
    true,
    false,
    2,
    1,
    DECK_RED,
    STAKE_WHITE,
    false,
    true
};

struct GameState g_game_state;

int g_run_info_tab = 0;

char *g_card_suits[4] = {
    "Hearts",
    "Clubs",
    "Diamonds",
    "Spades"
};

char *g_poker_hand_names[GAME_POKER_HAND_COUNT] =
{
    "",                 // GAME_POKER_HAND_NONE
    "High card",        // GAME_POKER_HAND_HIGH_CARD
    "Pair",             // GAME_POKER_HAND_PAIR
    "Two pair",         // GAME_POKER_HAND_TWO_PAIR
    "Three of a kind",  // GAME_POKER_HAND_THREE_OF_A_KIND
    "Straight",         // GAME_POKER_HAND_STRAIGHT
    "Flush",            // GAME_POKER_HAND_FLUSH
    "Full house",       // GAME_POKER_HAND_FULL_HOUSE
    "Four of a kind",   // GAME_POKER_HAND_FOUR_OF_A_KIND
    "Straight flush",   // GAME_POKER_HAND_STRAIGHT_FLUSH
    "Five of a kind",   // GAME_POKER_HAND_FIVE_OF_A_KIND
    "Flush house",      // GAME_POKER_HAND_FLUSH_HOUSE
    "Flush five"        // GAME_POKER_HAND_FLUSH_FIVE
};

struct JokerType g_joker_types[JOKER_TYPE_COUNT] = {
    { JOKER_TYPE_JOKER                   ,"Joker",2, JOKER_RARITY_COMMON, true, 0, 0,{ "#2+4#- Mult", "", "", "", "", "" }},
    { JOKER_TYPE_GREEDY_JOKER            ,"Greedy Joker",5, JOKER_RARITY_COMMON, true, 6, 1,{ "Played cards with #5Diamond#-", "suit give #2+3#- Mult", "when scored", "", "", "" }},
    { JOKER_TYPE_LUSTY_JOKER             ,"Lusty Joker",5, JOKER_RARITY_COMMON, true, 7, 1,{ "Played cards with #3Heart#-", "suit give #2+3#- Mult", "when scored", "", "", "" }},
    { JOKER_TYPE_WRATHFUL_JOKER          ,"Wrathful Joker",5, JOKER_RARITY_COMMON, true, 8, 1,{ "Played cards with Spade", "suit give #2+3#- Mult", "when scored", "", "", "" }},
    { JOKER_TYPE_GLUTTONOUS_JOKER        ,"Gluttonous Joker",5, JOKER_RARITY_COMMON, true, 9, 1,{ "Played cards with Club", "suit give #2+3#- Mult", "when scored", "", "", "" }},
    { JOKER_TYPE_JOLLY_JOKER             ,"Jolly Joker",3, JOKER_RARITY_COMMON, true, 2, 0,{ "#2+8#- Mult if played", "hand contains a #5Pair#-", "", "", "", "" }},
    { JOKER_TYPE_ZANY_JOKER              ,"Zany Joker",4, JOKER_RARITY_COMMON, true, 3, 0,{ "#2+12#- Mult if played", "hand contains a", "#5Three of a Kind#-", "", "", "" }},
    { JOKER_TYPE_MAD_JOKER               ,"Mad Joker",4, JOKER_RARITY_COMMON, true, 4, 0,{ "#2+10#- Mult if played", "hand contains", "a #5Two Pair", "", "", "" }},
    { JOKER_TYPE_CRAZY_JOKER             ,"Crazy Joker",4, JOKER_RARITY_COMMON, true, 5, 0,{ "#2+12#- Mult if played", "hand contains a", "#5Straight#-", "", "", "" }},
    { JOKER_TYPE_DROLL_JOKER             ,"Droll Joker",4, JOKER_RARITY_COMMON, true, 6, 0,{ "#2+10#- Mult if played", "hand contains a #5Flush#-", "", "", "", "" }},
    { JOKER_TYPE_SLY_JOKER               ,"Sly Joker",3, JOKER_RARITY_COMMON, true, 0, 14,{ "#3+50#- Chips if played", "hand contains a #5Pair#-", "", "", "", "" }},
    { JOKER_TYPE_WILY_JOKER              ,"Wily Joker",4, JOKER_RARITY_COMMON, true, 1, 14,{ "#3+100#- Chips if played", "hand contains a", "#5Three of a Kind#-", "", "", "" }},
    { JOKER_TYPE_CLEVER_JOKER            ,"Clever Joker",4, JOKER_RARITY_COMMON, true, 2, 14,{ "#3+80#- Chips if played", "hand contains", "a #5Two Pair", "", "", "" }},
    { JOKER_TYPE_DEVIOUS_JOKER           ,"Devious Joker",4, JOKER_RARITY_COMMON, true, 3, 14,{ "#3+100#- Chips if played", "hand contains a", "#5Straight#-", "", "", "" }},
    { JOKER_TYPE_CRAFTY_JOKER            ,"Crafty Joker",4, JOKER_RARITY_COMMON, true, 4, 14,{ "#3+80#- Chips if played", "hand contains a #5Flush#-", "", "", "", "" }},
    { JOKER_TYPE_HALF_JOKER              ,"Half Joker",5, JOKER_RARITY_COMMON, true, 7, 0,{ "#2+20#- Mult if played", " hand contains #53#- or", "fewer cards", "", "", "" }},
    { JOKER_TYPE_JOKER_STENCIL           ,"Joker Stencil",8, JOKER_RARITY_UNCOMMON, true, 2, 5,{ "#1#cx1#- Mult for each", "empty #5Joker#- slot.", "Joker Stencil included", "", "(Currently #1#cx#j#-)", "" }},
    { JOKER_TYPE_FOUR_FINGERS            ,"Four Fingers",7, JOKER_RARITY_UNCOMMON, true, 6, 6,{ "All #5Flushes#- and #5Straights#-", "can be made with 4 cards", "", "", "", "" }},
    { JOKER_TYPE_MIME                    ,"Mime",5, JOKER_RARITY_UNCOMMON, true, 4, 1,{ "Retrigger all card", "#5held in hand#- abilities", "", "", "", "" }},
    { JOKER_TYPE_CREDIT_CARD             ,"Credit Card",1, JOKER_RARITY_COMMON, true, 5, 1,{ "Go up to #2-$20#- in debt", "", "", "", "", "" }},
    { JOKER_TYPE_CEREMONIAL_DAGGER       ,"Ceremonial Dagger",6, JOKER_RARITY_UNCOMMON, true, 5, 5,{ "When #5Blind#- is selected,", "destroy Joker to the", "right and permanently", "add #5double#- its", "sell value to this #2Mult#-", "(Currently #2+#j#- Mult)" }},
    { JOKER_TYPE_BANNER                  ,"Banner",5, JOKER_RARITY_COMMON, true, 1, 2,{ "#3+30#- Chips for each", "remaining #5discard#-", "", "", "", "" }},
    { JOKER_TYPE_MYSTIC_SUMMIT           ,"Mystic Summit",5, JOKER_RARITY_COMMON, true, 2, 2,{ "#2+15#- Mult when", "#50#- discards remaining", "", "", "", "" }},
    { JOKER_TYPE_MARBLE_JOKER            ,"Marble Joker",6, JOKER_RARITY_UNCOMMON, true, 3, 2,{ "Adds one #5Stone#- card", "to the deck when", "#5Blind#- is selected", "", "", "" }},
    { JOKER_TYPE_LOYALTY_CARD            ,"Loyalty Card",5, JOKER_RARITY_UNCOMMON, true, 4, 2,{ "#c#1x4#- Mult every", "#56#- hands played", "", "#j remaining", "", "" }},
    { JOKER_TYPE_8_BALL                  ,"8 Ball",5, JOKER_RARITY_COMMON, true, 0, 5,{ "#41 in 4#- chance for each", "played #58#- to create", "a #6Tarot#- card when scored", "", "", "" }},
    { JOKER_TYPE_MISPRINT                ,"Misprint",4, JOKER_RARITY_COMMON, true, 6, 2,{ "#2+0-23#- Mult", "", "", "", "", "" }},
    { JOKER_TYPE_DUSK                    ,"Dusk",5, JOKER_RARITY_UNCOMMON, true, 4, 7,{ "Retrigger all played", "cards in #5final#-", "#5hand#- of the round", "", "", "" }},
    { JOKER_TYPE_RAISED_FIST             ,"Raised Fist",5, JOKER_RARITY_COMMON, true, 8, 2,{ "Adds #5double#- the rank", "of #5lowest#- ranked", "card held in hand", "to Mult", "", "" }},
    { JOKER_TYPE_CHAOS_THE_CLOWN         ,"Chaos the Clown",4, JOKER_RARITY_COMMON, true, 1, 0,{ "#51#- free #4Reroll#- per shop", "", "", "", "", "" }},
    { JOKER_TYPE_FIBONACCI               ,"Fibonacci",8, JOKER_RARITY_UNCOMMON, true, 1, 5,{ "Each played #5Ace#-, #52#-, #53#-,", "#55#-, or #58#- gives", "#2+8#- Mult when scored", "", "", "" }},
    { JOKER_TYPE_STEEL_JOKER             ,"Steel Joker",7, JOKER_RARITY_UNCOMMON, true, 7, 2,{ "Gives #c#1x0.2#- Mult for each", "#5Steel Card#- in your", "#5full deck#-", "(Currently #c#1x#j#- Mult)", "", "" }},
    { JOKER_TYPE_SCARY_FACE              ,"Scary Face",4, JOKER_RARITY_COMMON, true, 2, 3,{ "Played #5face#- cards give", " #3+30#- Chips when scored", "", "", "", "" }},
    { JOKER_TYPE_ABSTRACT_JOKER          ,"Abstract Joker",4, JOKER_RARITY_COMMON, true, 3, 3,{ "#2+3#- Mult for each", "Joker card", "(Currently #2+#j#- Mult)", "", "", "" }},
    { JOKER_TYPE_DELAYED_GRAT            ,"Delayed Gratification",4, JOKER_RARITY_COMMON, true, 4, 3,{ "Earn #5$2#- per #5discard#-", "if no discards are used", "by end of the round", "", "", "" }},
    { JOKER_TYPE_HACK                    ,"Hack",6, JOKER_RARITY_UNCOMMON, true, 5, 2,{ "Retrigger each played", "#52#-, #53#-, #54#-, or #55#-", "", "", "", "" }},
    { JOKER_TYPE_PAREIDOLIA              ,"Pareidolia",5, JOKER_RARITY_UNCOMMON, true, 6, 3,{ "All cards are considered", "#5face#- cards", "", "", "", "" }},
    { JOKER_TYPE_GROS_MICHEL             ,"Gros Michel",5, JOKER_RARITY_COMMON, true, 7, 6,{ "#2+15#- Mult", "#41 in 6#- chance this", "is destroyed at", "the end of round.", "", "" }},
    { JOKER_TYPE_EVEN_STEVEN             ,"Even Steven",4, JOKER_RARITY_COMMON, true, 8, 3,{ "Played cards with", "#5even#- rank give", "#2+4#- Mult when scored", "", "", "" }},
    { JOKER_TYPE_ODD_TODD                ,"Odd Todd",4, JOKER_RARITY_COMMON, true, 9, 3,{ "Played cards with", "#5odd#- rank give", "#3+31#- Chips when scored", "", "", "" }},
    { JOKER_TYPE_SCHOLAR                 ,"Scholar",4, JOKER_RARITY_COMMON, true, 0, 4,{ "Played #5Aces#- give", "#3+20#- Chips and", "#2+4#- Mult when scored", "", "", "" }},
    { JOKER_TYPE_BUSINESS_CARD           ,"Business Card",4, JOKER_RARITY_COMMON, true, 1, 4,{ "Played #5face#- cards have", " a #41 in 2#- chance", "to give #5$2#- when scored", "", "", "" }},
    { JOKER_TYPE_SUPERNOVA               ,"Supernova",5, JOKER_RARITY_COMMON, true, 2, 4,{ "Adds the number of times", "#5poker hand#- has been", "played this run to Mult", "", "", "" }},
    { JOKER_TYPE_RIDE_THE_BUS            ,"Ride the Bus",6, JOKER_RARITY_COMMON, true, 1, 6,{ "This Joker gains", "#2+1#- Mult per #5consecutive#-", "hand played without", "a scoring #5face#- card", "(Currently #2+#j#- Mult)", "" }},
    { JOKER_TYPE_SPACE_JOKER             ,"Space Joker",5, JOKER_RARITY_UNCOMMON, true, 3, 5,{ "#41 in 4#- chance to", "upgrade level of", "played #5poker hand#-", "", "", "" }},
    { JOKER_TYPE_EGG                     ,"Egg",4, JOKER_RARITY_COMMON, true, 0, 10,{ "Gains #7$3#- of", "#5sell value#- at", "end of round", "", "", "" }},
    { JOKER_TYPE_BURGLAR                 ,"Burglar",6, JOKER_RARITY_UNCOMMON, true, 1, 10,{ "When #5Blind#- is selected,", " gain #3+3#- Hands and", "lose #5all discards#-", "", "", "" }},
    { JOKER_TYPE_BLACKBOARD              ,"Blackboard",6, JOKER_RARITY_UNCOMMON, true, 2, 10,{ "#1#c X3 #- Mult if all", "cards held in hand", "are #5Spades#- or #5Clubs", "", "", "" }},
    { JOKER_TYPE_RUNNER                  ,"Runner",5, JOKER_RARITY_COMMON, true, 3, 10,{ "Gains #3+15#- Chips", "if played hand", "contains a #5Straight", "(Currently #3+#j Chips)", "", "" }},
    { JOKER_TYPE_ICE_CREAM               ,"Ice Cream",5, JOKER_RARITY_COMMON, true, 4, 10,{ "#3+#j#- Chips", "#3-5#- Chips for", "every hand played", "", "", "" }},
    { JOKER_TYPE_DNA                     ,"DNA",8, JOKER_RARITY_RARE, true, 5, 10,{ "If #5first hand#- of round has", "only #51#- card, add a", "permanent copy to deck", "and draw it to #5hand#-", "", "" }},
    { JOKER_TYPE_SPLASH                  ,"Splash",3, JOKER_RARITY_COMMON, true, 6, 10,{ "Every #5played card#-", "counts in scoring", "", "", "", "" }},
    { JOKER_TYPE_BLUE_JOKER              ,"Blue Joker",5, JOKER_RARITY_COMMON, true, 7, 10,{ "#3+2#- Chips for each", "remaining card in #5deck#-", "", "(Currently #3+#j#- Chips)", "", "" }},
    { JOKER_TYPE_SIXTH_SENSE             ,"Sixth Sense",6, JOKER_RARITY_UNCOMMON, true, 8, 10,{ "If #5first hand#- of round is", "a single #56#-, destroy it and", "create a #7Spectral#- card", "(Must have room)", "", "" }},
    { JOKER_TYPE_CONSTELLATION           ,"Constellation",6, JOKER_RARITY_UNCOMMON, true, 9, 10,{ "Gains #1#c X0.1 #- Mult", "per #7Planet#- card used", "(Currently #1#c X#j  Mult)", "", "", "" }},
    { JOKER_TYPE_HIKER                   ,"Hiker",5, JOKER_RARITY_UNCOMMON, true, 0, 11,{ "Every played #5card#-", "permanently gains", "#2+5#- Chips when scored", "", "", "" }},
    { JOKER_TYPE_FACELESS_JOKER          ,"Faceless Joker",4, JOKER_RARITY_COMMON, true, 1, 11,{ "Earn #5$5#- if #53#- or more", "#5face cards#- are", "discarded at", "the same time", "", "" }},
    { JOKER_TYPE_GREEN_JOKER             ,"Green Joker",4, JOKER_RARITY_COMMON, true, 2, 11,{ "#2+1#- Mult per hand played", "#2-1#- Mult per discard", "(Currently #2+#j#- Mult)", "", "", "" }},
    { JOKER_TYPE_SUPERPOSITION           ,"Superposition",4, JOKER_RARITY_COMMON, true, 3, 11,{ "Create a #6Tarot#- card", "if poker hand contains", "an #5Ace#- and a #5Straight#-", "", "", "" }},
    { JOKER_TYPE_TO_DO_LIST              ,"To Do List",4, JOKER_RARITY_COMMON, true, 4, 11,{ "Earn #5$4#- if", " poker hand is a", "#5#j#-", "", "(poker hand changes", "at end of round)" }},
    { JOKER_TYPE_CAVENDISH               ,"Cavendish",4, JOKER_RARITY_COMMON, false, 5, 11,{ "#c#1x3#- Mult", "#41 in 1000#- chance this", "card is destroyed", "at the end of round", "", "" }},
    { JOKER_TYPE_CARD_SHARP              ,"Card Sharp",6, JOKER_RARITY_UNCOMMON, true, 6, 11,{ "#1#c X3 #- Mult if played", "#5poker hand#- has already", "been played this round", "", "", "" }},
    { JOKER_TYPE_RED_CARD                ,"Red Card",5, JOKER_RARITY_COMMON, true, 7, 11,{ "Gains #2+3#- Mult when any", "#5Booster Pack#- is skipped", "(Currently #2+#j Mult)", "", "", "" }},
    { JOKER_TYPE_MADNESS                 ,"Madness",7, JOKER_RARITY_UNCOMMON, true, 8, 11,{ "When #5Blind#- is selected,", "gain #1#cX0.5#- Mult and", "#5destroy#- a random Joker", "(not on Boss Blinds)", "", "" }},
    { JOKER_TYPE_SQUARE_JOKER            ,"Square Joker",4, JOKER_RARITY_COMMON, true, 9, 11,{ "Gains #3+4#- Chips if", "played hand has", "exactly #54#- cards", "(Currently #3#j Chips)", "", "" }},
    { JOKER_TYPE_SEANCE                  ,"Seance",6, JOKER_RARITY_UNCOMMON, true, 0, 12,{ "If #5poker hand#- is a", "#5Straight Flush#-, create a", "random #7Spectral#- card", "(Must have room)", "", "" }},
    { JOKER_TYPE_RIFF_RAFF               ,"Riff-Raff",6, JOKER_RARITY_COMMON, true, 1, 12,{ "When #5Blind#- is selected,", " create #52#- #3Common#- #5Jokers#-", "", "", "", "" }},
    { JOKER_TYPE_VAMPIRE                 ,"Vampire",7, JOKER_RARITY_UNCOMMON, true, 2, 12,{ "Gains #1#c X0.1 #- Mult per", "#5scoring Enhanced card#- played,", "removes card #5Enhancement", "(Currently #1#c X#j  Mult)", "", "" }},
    { JOKER_TYPE_SHORTCUT                ,"Shortcut",7, JOKER_RARITY_UNCOMMON, true, 3, 12,{ "Allows #5Straights#- to be", "made with gaps of #51 rank", "(ex: #52 3 5 7 8)", "", "", "" }},
    { JOKER_TYPE_HOLOGRAM                ,"Hologram",7, JOKER_RARITY_UNCOMMON, true, 4, 12,{ "Gains #1#c X0.25 #- Mult", "per #5playing card#- added", "to your deck", "(Currently #1#c X#j  Mult)", "", "" }},
    { JOKER_TYPE_VAGABOND                ,"Vagabond",8, JOKER_RARITY_RARE, true, 5, 12,{ "Create a #6Tarot#- card", "if hand is played", "with #5$4#- or less", "", "", "" }},
    { JOKER_TYPE_BARON                   ,"Baron",8, JOKER_RARITY_RARE, true, 6, 12,{ "Each #5King#- held", "in hand gives", "#c#1x1.5#- Mult", "", "", "" }},
    { JOKER_TYPE_CLOUD_9                 ,"Cloud 9",7, JOKER_RARITY_UNCOMMON, true, 7, 12,{ "Earn #7$1#- for each", "#59#- in your #5full deck", "at end of round", "(Currently #7$#j#-)", "", "" }},
    { JOKER_TYPE_ROCKET                  ,"Rocket",6, JOKER_RARITY_UNCOMMON, true, 8, 12,{ "Earn #5$#j#- at end", "of round. Payout", "increases by #5$2#-", "when #5Boss Blind#-", "is defeated", "" }},
    { JOKER_TYPE_OBELISK                 ,"Obelisk",8, JOKER_RARITY_RARE, true, 9, 12,{ "#1#c X0.2 #- Mult per", "consecutive hand played", "without playing your", "most played #5poker hand", "(Currently #1#c X#j  Mult)", "" }},
    { JOKER_TYPE_MIDAS_MASK              ,"Midas Mask",7, JOKER_RARITY_UNCOMMON, true, 0, 13,{ "All played #5face#- cards", "become #5Gold#- cards", "when scored", "", "", "" }},
    { JOKER_TYPE_LUCHADOR                ,"Luchador",5, JOKER_RARITY_UNCOMMON, true, 1, 13,{ "Sell this card to", "disable the current", "#5Boss Blind", "", "", "" }},
    { JOKER_TYPE_PHOTOGRAPH              ,"Photograph",5, JOKER_RARITY_COMMON, true, 2, 13,{ "First played #5face#-", "card gives #c#1x2#- Mult", "when scored", "", "", "" }},
    { JOKER_TYPE_GIFT_CARD               ,"Gift Card",6, JOKER_RARITY_UNCOMMON, true, 3, 13,{ "Add #7$1#- of #5sell value", "to every #5Joker#- and", "#5Consumable#- card at", "end of round", "", "" }},
    { JOKER_TYPE_TURTLE_BEAN             ,"Turtle Bean",6, JOKER_RARITY_UNCOMMON, true, 4, 13,{ "#5+#j#- hand size,", "reduces by", "#21#- every round", "", "", "" }},
    { JOKER_TYPE_EROSION                 ,"Erosion",6, JOKER_RARITY_UNCOMMON, true, 5, 13,{ "#2+4#- Mult for each", "card below #552", "in your full deck", "(Currently #2+#j Mult)", "", "" }},
    { JOKER_TYPE_RESERVED_PARKING        ,"Reserved Parking",6, JOKER_RARITY_COMMON, true, 6, 13,{ "Each #5face#- card", "held in hand has", "a #41 in 2#- chance", "to give #7$1", "", "" }},
    { JOKER_TYPE_MAIL_IN_REBATE          ,"Mail-In Rebate",4, JOKER_RARITY_COMMON, true, 7, 13,{ "Earn #7$5#- for each", "discarded #5#j#-, rank", "changes every round", "", "", "" }},
    { JOKER_TYPE_TO_THE_MOON             ,"To the Moon",5, JOKER_RARITY_UNCOMMON, true, 8, 13,{ "Earn an extra #5$1#-", "of interest for", "every #5$5#- you have", "at end of round", "", "" }},
    { JOKER_TYPE_HALLUCINATION           ,"Hallucination",4, JOKER_RARITY_COMMON, true, 9, 13,{ "#41 in 2#- chance to create", "a #6Tarot#- card when any", "#5Booster Pack#- is opened", "(Must have room)", "", "" }},
    { JOKER_TYPE_FORTUNE_TELLER          ,"Fortune Teller",6, JOKER_RARITY_COMMON, true, 7, 5,{ "#2+1#- Mult per #6Tarot", "card used this run", "(Currently #2+#j)", "", "", "" }},
    { JOKER_TYPE_JUGGLER                 ,"Juggler",4, JOKER_RARITY_COMMON, true, 0, 1,{ "#5+1#- hand size", "", "", "", "", "" }},
    { JOKER_TYPE_DRUNKARD                ,"Drunkard",4, JOKER_RARITY_COMMON, true, 1, 1,{ "#2+1#- discard", "each round", "", "", "", "" }},
    { JOKER_TYPE_STONE_JOKER             ,"Stone Joker",6, JOKER_RARITY_UNCOMMON, true, 9, 0,{ "This Joker gains #3+25#- Chips", "for each #5Stone Card", "in your full deck", "(Currently #3+#j Chips)", "", "" }},
    { JOKER_TYPE_GOLDEN_JOKER            ,"Golden Joker",6, JOKER_RARITY_COMMON, true, 9, 2,{ "Earn #5$4#-", "at end of round", "", "", "", "" }},
    { JOKER_TYPE_LUCKY_CAT               ,"Lucky Cat",6, JOKER_RARITY_UNCOMMON, true, 5, 14,{ "This Joker gains", "#c#1x0.25#- Mult every time", "a #5Lucky#- card", "#4successfully#- triggers", "(Currently #c#1x#j#- Mult)", "" }},
    { JOKER_TYPE_BASEBALL_CARD           ,"Baseball Card",8, JOKER_RARITY_RARE, true, 6, 14,{ "#4Uncommon#- Jokers", "each give #1#c X1.5 #- Mult", "", "", "", "" }},
    { JOKER_TYPE_BULL                    ,"Bull",6, JOKER_RARITY_UNCOMMON, true, 7, 14,{ "#3+2#- Chips for each", "#5$1#- you have", "(Currently #3+#j#- Chips)", "", "", "" }},
    { JOKER_TYPE_DIET_COLA               ,"Diet Cola",6, JOKER_RARITY_UNCOMMON, true, 8, 14,{ "Sell this card to", "create a free", "#5Double Tag", "", "", "" }},
    { JOKER_TYPE_TRADING_CARD            ,"Trading Card",6, JOKER_RARITY_UNCOMMON, true, 9, 14,{ "If #5first discard#- of round", "has only #51#- card, destroy", "it and earn #7$3", "", "", "" }},
    { JOKER_TYPE_FLASH_CARD              ,"Flash Card",5, JOKER_RARITY_UNCOMMON, true, 0, 15,{ "#2+2#- Mult per", "#5reroll#- in the shop", "(Currently #2+#j Mult)", "", "", "" }},
    { JOKER_TYPE_POPCORN                 ,"Popcorn",5, JOKER_RARITY_COMMON, true, 1, 15,{ "#2+#j#- Mult", "#2-4#- Mult per", "round played", "", "", "" }},
    { JOKER_TYPE_SPARE_TROUSERS          ,"Spare Trousers",6, JOKER_RARITY_UNCOMMON, true, 4, 15,{ "This Joker gains", "#2+2#- Mult if played hand", "contains a #5Two Pair#-", "(Currently #2+#j#- Mult)", "", "" }},
    { JOKER_TYPE_ANCIENT_JOKER           ,"Ancient Joker",8, JOKER_RARITY_RARE, true, 7, 15,{ "Each played card with", "#5#j#- gives", "#c#1x1.5#- Mult when scored", "", "(suit changes at", "end of round)" }},
    { JOKER_TYPE_RAMEN                   ,"Ramen",6, JOKER_RARITY_UNCOMMON, true, 2, 15,{ "#1#c X#j #- Mult,", "loses #1#c X0.01 #- Mult", "per #5card#- discarded", "", "", "" }},
    { JOKER_TYPE_WALKIE_TALKIE           ,"Walkie Talkie",4, JOKER_RARITY_COMMON, true, 8, 15,{ "Each played #510#- or #54#-", "gives #3+10#- Chips and", "#2+4#- Mult when scored", "", "", "" }},
    { JOKER_TYPE_SELTZER                 ,"Seltzer",6, JOKER_RARITY_UNCOMMON, true, 3, 15,{ "Retrigger all", "cards played for", "the next #510#- hands", "", "", "" }},
    { JOKER_TYPE_CASTLE                  ,"Castle",6, JOKER_RARITY_UNCOMMON, true, 9, 15,{ "This Joker gains #3+3#- Chips", "per discarded card of the", "suit shown, which changes", "every round (#j)", "", "" }},
    { JOKER_TYPE_SMILEY_FACE             ,"Smiley Face",4, JOKER_RARITY_COMMON, true, 6, 15,{ "Played #5face#- cards", "give #2+5#- Mult", "when scored", "", "", "" }},
    { JOKER_TYPE_CAMPFIRE                ,"Campfire",9, JOKER_RARITY_RARE, true, 5, 15,{ "This Joker gains #1#cX0.25#- Mult", "for each card #5sold#-, resets", "when #5Boss Blind#- is defeated", "(Currently #1#c X#j  Mult)", "", "" }},
    { JOKER_TYPE_GOLDEN_TICKET           ,"Golden Ticket",5, JOKER_RARITY_COMMON, true, 5, 3,{ "Played #5Gold#- cards", "earn #5$4#- when scored", "", "", "", "" }},
    { JOKER_TYPE_MR_BONES                ,"Mr. Bones",5, JOKER_RARITY_UNCOMMON, true, 3, 4,{ "Prevents Death", "if chips scored", "are at least #525%", "of required chips", "#2self destructs", "" }},
    { JOKER_TYPE_ACROBAT                 ,"Acrobat",6, JOKER_RARITY_UNCOMMON, true, 2, 1,{ "#1#cx3#- Mult on", "#5final hand#-", "of round", "", "", "" }},
    { JOKER_TYPE_SOCK_AND_BUSKIN         ,"Sock and Buskin",6, JOKER_RARITY_UNCOMMON, true, 3, 1,{ "Retrigger all played", "#5face#- cards", "", "", "", "" }},
    { JOKER_TYPE_SWASHBUCKLER            ,"Swashbuckler",4, JOKER_RARITY_COMMON, true, 9, 5,{ "Adds the sell value of", "all other owned #5Jokers#-", "to Mult", "(Currently #2+#j#- Mult)", "", "" }},
    { JOKER_TYPE_TROUBADOUR              ,"Troubadour",6, JOKER_RARITY_UNCOMMON, true, 0, 2,{ "#5+2#- hand size,", "#3-1#- hand per round", "", "", "", "" }},
    { JOKER_TYPE_CERTIFICATE             ,"Certificate",6, JOKER_RARITY_UNCOMMON, true, 8, 8,{ "When round begins,", "add a random #5playing", "#5card#- with a random", "#5seal#- to your hand", "", "" }},
    { JOKER_TYPE_SMEARED_JOKER           ,"Smeared Joker",7, JOKER_RARITY_UNCOMMON, true, 4, 6,{ "#5Hearts#- and #5Diamonds#-", "count as the same suit,", "#5Spades#- and #5Clubs#-", "count as the same suit", "", "" }},
    { JOKER_TYPE_THROWBACK               ,"Throwback",6, JOKER_RARITY_UNCOMMON, true, 5, 7,{ "#1#c X0.25 #- Mult for each", "#5Blind#- skipped this run", "(Currently #1#c X#j  Mult)", "", "", "" }},
    { JOKER_TYPE_HANGING_CHAD            ,"Hanging Chad",4, JOKER_RARITY_COMMON, true, 9, 6,{ "Retrigger #5first#- played", "card used in scoring", "#52 times#-", "", "", "" }},
    { JOKER_TYPE_ROUGH_GEM               ,"Rough Gem",7, JOKER_RARITY_UNCOMMON, true, 9, 7,{ "Played cards with", "#5Diamond#- suit earn", "#5$1#- when scored ", "", "", "" }},
    { JOKER_TYPE_BLOODSTONE              ,"Bloodstone",7, JOKER_RARITY_UNCOMMON, true, 0, 8,{ "#41 in 2#- chance for", "played cards with", "#5Heart#- suit to give", "#1#cx1.5#- Mult when scored", "", "" }},
    { JOKER_TYPE_ARROWHEAD               ,"Arrowhead",7, JOKER_RARITY_UNCOMMON, true, 1, 8,{ "Played cards with", "#5Spade#- suit give", "#3+50#- Chips when scored", "", "", "" }},
    { JOKER_TYPE_ONYX_AGATE              ,"Onyx Agate",7, JOKER_RARITY_UNCOMMON, true, 2, 8,{ "Played cards with", "#5Club#- suit give", "#2+7#- Mult when scored", "", "", "" }},
    { JOKER_TYPE_GLASS_JOKER             ,"Glass Joker",6, JOKER_RARITY_UNCOMMON, true, 1, 3,{ "Gains #1#c X0.75 #- Mult", "for every #5Glass Card", "that is destroyed", "(Currently #1#c X#j  Mult)", "", "" }},
    { JOKER_TYPE_SHOWMAN                 ,"Showman",5, JOKER_RARITY_UNCOMMON, true, 6, 5,{ "#5Joker#-, #6Tarot#-, #7Planet#-,", "and #7Spectral#- cards may", "appear multiple times", "", "", "" }},
    { JOKER_TYPE_FLOWERPOT               ,"Flower Pot",6, JOKER_RARITY_UNCOMMON, true, 0, 6,{ "#1#c X3 #- Mult if played", "hand has a scoring", "#5Diamond#- card, #5Club#- card,", "#5Heart#- card, and #5Spade#- card", "", "" }},
    { JOKER_TYPE_BLUEPRINT               ,"Blueprint",10, JOKER_RARITY_RARE, true, 0, 3,{ "Copies ability of", "#5Joker#- to the right", "", "", "", "" }},
    { JOKER_TYPE_WEE_JOKER               ,"Wee Joker",8, JOKER_RARITY_RARE, true, 0, 0,{ "This Joker gains", "#3+8#- Chips when each", "played #52#- is scored", "(Currently #3+#j Chips)", "", "" }},
    { JOKER_TYPE_MERRY_ANDY              ,"Merry Andy",7, JOKER_RARITY_UNCOMMON, true, 8, 0,{ "#2+3#- discards each", "round,", "#2-1#- hand size", "", "", "" }},
    { JOKER_TYPE_OOPS_ALL_6S             ,"Oops! All 6s",4, JOKER_RARITY_UNCOMMON, true, 5, 6,{ "Doubles all #5listed#-", "probabilities", "", "", "", "" }},
    { JOKER_TYPE_THE_IDOL                ,"The Idol",6, JOKER_RARITY_UNCOMMON, true, 6, 7,{ "Each played #5#j#- gives", "#1#cX2#- Mult when scored", "Card changes every round", "", "", "" }},
    { JOKER_TYPE_SEEING_DOUBLE           ,"Seeing Double",6, JOKER_RARITY_UNCOMMON, true, 4, 4,{ "#1#c X2 #- Mult if played", "hand has a scoring", "#5Club#- card and a scoring", "card of any other #5suit", "", "" }},
    { JOKER_TYPE_MATADOR                 ,"Matador",7, JOKER_RARITY_UNCOMMON, true, 4, 5,{ "Earn #7$8#- if played", "hand triggers the", "#5Boss Blind#- ability", "", "", "" }},
    { JOKER_TYPE_HIT_THE_ROAD            ,"Hit the Road",8, JOKER_RARITY_RARE, true, 8, 5,{ "Gains #1#c X0.5 #- Mult", "per discarded", "#5Jack#- this round", "(Currently #1#c X#j  Mult)", "", "" }},
    { JOKER_TYPE_THE_DUO                 ,"The Duo",8, JOKER_RARITY_RARE, true, 5, 4,{ "#1#cx2#- Mult if played", "hand contains a #5Pair#-", "", "", "", "" }},
    { JOKER_TYPE_THE_TRIO                ,"The Trio",8, JOKER_RARITY_RARE, true, 6, 4,{ "#1#cx3#- Mult if played", "hand contains a", "#5Three of a Kind#-", "", "", "" }},
    { JOKER_TYPE_THE_FAMILY              ,"The Family",8, JOKER_RARITY_RARE, true, 7, 4,{ "#1#cx4#- Mult if played", "hand contains a", "#5Four of a Kind#-", "", "", "" }},
    { JOKER_TYPE_THE_ORDER               ,"The Order",8, JOKER_RARITY_RARE, true, 8, 4,{ "#1#cx3#- Mult if played", "hand contains a", "#5Straight#-", "", "", "" }},
    { JOKER_TYPE_THE_TRIBE               ,"The Tribe",8, JOKER_RARITY_RARE, true, 9, 4,{ "#1#cx2#- Mult if played", "hand contains a", "#5Flush#-", "", "", "" }},
    { JOKER_TYPE_STUNTMAN                ,"Stuntman",7, JOKER_RARITY_RARE, true, 8, 6,{ "#3+250#- Chips,", "#5-2#- hand size", "", "", "", "" }},
    { JOKER_TYPE_INVISIBLE_JOKER         ,"Invisible Joker",8, JOKER_RARITY_RARE, true, 1, 7,{ "After #52#- rounds,", "sell this card to", "#5Duplicate#- a random Joker", "(Currently #5#j/2)", "", "" }},
    { JOKER_TYPE_BRAINSTORM              ,"Brainstorm",10, JOKER_RARITY_RARE, true, 7, 7,{ "Copies the ability", "of leftmost #5Joker#-", "", "", "", "" }},
    { JOKER_TYPE_SATELLITE               ,"Satellite",6, JOKER_RARITY_UNCOMMON, true, 8, 7,{ "Earn #7$1#- at end of", "round per unique #7Planet", "card used this run", "(Currently #7$#j)", "", "" }},
    { JOKER_TYPE_SHOOT_THE_MOON          ,"Shoot the Moon",5, JOKER_RARITY_COMMON, true, 2, 6,{ "#2+13#- Mult for", "each #5Queen", "held in hand", "", "", "" }},
    { JOKER_TYPE_DRIVERS_LICENSE         ,"Driver's License",7, JOKER_RARITY_RARE, true, 0, 7,{ "#1#c X3 #- Mult if you have", "at least #516#- Enhanced", "cards in your full deck", "(Currently #5#j)", "", "" }},
    { JOKER_TYPE_CARTOMANCER             ,"Cartomancer",6, JOKER_RARITY_UNCOMMON, true, 7, 3,{ "Create a #6Tarot#- card", "when #5Blind#- is selected", "(Must have room)", "", "", "" }},
    { JOKER_TYPE_ASTRONOMER              ,"Astronomer",8, JOKER_RARITY_UNCOMMON, true, 2, 7,{ "All #7Planet#- cards and", "#7Celestial Packs#- in", "the shop are #5free", "", "", "" }},
    { JOKER_TYPE_BURNT_JOKER             ,"Burnt Joker",8, JOKER_RARITY_RARE, true, 3, 7,{ "Upgrade the level of", "the first #5discarded", "poker hand each round", "", "", "" }},
    { JOKER_TYPE_BOOTSTRAPS              ,"Bootstraps",7, JOKER_RARITY_UNCOMMON, true, 9, 8,{ "#2+2#- Mult for every", "#7$5#- you have", "", "", "", "" }},
    { JOKER_TYPE_CANIO                   ,"Canio",20, JOKER_RARITY_LEGENDARY, false, 3, 8,{ "Gains #1#c X1 #- Mult when", "a #5face#- card", "is destroyed", "(Currently #1#c X#j  Mult)", "", "" }},
    { JOKER_TYPE_TRIBOULET               ,"Triboulet",20, JOKER_RARITY_LEGENDARY, false, 4, 8,{ "Played #5Kings#- and", "#5Queens#- each give", "#1#c X2 #- Mult when scored", "", "", "" }},
    { JOKER_TYPE_YORICK                  ,"Yorick",20, JOKER_RARITY_LEGENDARY, false, 5, 8,{ "Gains #1#cX1#- Mult every", "#523#- cards discarded", "(Currently #1#cX#j#- Mult)", "", "", "" }},
    { JOKER_TYPE_CHICOT                  ,"Chicot",20, JOKER_RARITY_LEGENDARY, false, 6, 8,{ "Disables effect of", "every #5Boss Blind", "", "", "", "" }},
    { JOKER_TYPE_PARKEO                  ,"Perkeo",20, JOKER_RARITY_LEGENDARY, false, 7, 8,{ "Creates a #6Negative#- copy of", "#51#- random #5consumable", "card in your possession", "at the end of the #5shop", "", "" }},
};

struct PlanetType g_planet_types[PLANET_TYPE_COUNT] = {
    { PLANET_TYPE_PLUTO   , "Pluto",    GAME_POKER_HAND_HIGH_CARD,       1, 10, 8, 3},
    { PLANET_TYPE_MERCURY , "Mercury",  GAME_POKER_HAND_PAIR,            1, 15, 0, 3},
    { PLANET_TYPE_URANUS  , "Uranus",   GAME_POKER_HAND_TWO_PAIR,        1, 20, 6, 3},
    { PLANET_TYPE_VENUS   , "Venus",    GAME_POKER_HAND_THREE_OF_A_KIND, 2, 20, 1, 3},
    { PLANET_TYPE_SATURN  , "Saturn",   GAME_POKER_HAND_STRAIGHT,        3, 30, 5, 3},
    { PLANET_TYPE_JUPITER , "Jupiter",  GAME_POKER_HAND_FLUSH,           2, 15, 4, 3},
    { PLANET_TYPE_EARTH   , "Earth",    GAME_POKER_HAND_FULL_HOUSE,      2, 25, 2, 3},
    { PLANET_TYPE_MARS    , "Mars",     GAME_POKER_HAND_FOUR_OF_A_KIND,  3, 30, 3, 3},
    { PLANET_TYPE_NEPTUNE , "Neptune",  GAME_POKER_HAND_STRAIGHT_FLUSH,  4, 40, 7, 3},
    { PLANET_TYPE_PLANET_X, "Planet X", GAME_POKER_HAND_FIVE_OF_A_KIND,  3, 35, 9, 2},
    { PLANET_TYPE_CERES    ,"Ceres",    GAME_POKER_HAND_FLUSH_HOUSE,     4, 40, 8, 2},
    { PLANET_TYPE_ERIS     ,"Eris",     GAME_POKER_HAND_FLUSH_FIVE,      3, 50, 3, 2}
};

struct TarotType g_tarot_types[TAROT_TYPE_COUNT] = {
    { TAROT_TYPE_FOOL         , "The Fool",             0, 0, 0, 0, { "Creates a copy of the", "last Tarot or", "Planet card used.", "(#5#t#-)" } },
    { TAROT_TYPE_MAGICIAN     , "The Magician",         1, 2, 1, 0, { "Enhances #52#- selected", "cards to #5Lucky Cards#-", "", "" } },
    { TAROT_TYPE_PRIESTESS    , "The High Priestess",   0, 0, 2, 0, { "Creates up to #52#- random", "Planet cards", "", "" } },
    { TAROT_TYPE_EMPRESS      , "The Empress",          1, 2, 3, 0, { "Enhances #52#- selected", "cards to Mult Cards", "", "" } },
    { TAROT_TYPE_EMPEROR      , "The Emperor",          0, 0, 4, 0, { "Creates up to", "#52#- random #6Tarot#- cards", "", "" } },
    { TAROT_TYPE_HIEROPHANT   , "The Hierophant",       1, 2, 5, 0, { "Enhances #52#- selected", "cards to #5Bonus Cards#-", "", "" } },
    { TAROT_TYPE_LOVERS       , "The Lovers",           1, 1, 6, 0, { "Enhances #51#- selected", "card into a #5Wild Card#-", "", "" } },
    { TAROT_TYPE_CHARIOT      , "The Chariot",          1, 1, 7, 0, { "Enhances #51#- selected", "card into a #5Steel Card#-", "", "" } },
    { TAROT_TYPE_JUSTICE      , "Justice",              1, 1, 8, 0, { "Enhances #51#- selected", "card into a #5Glass Card#-", "", "" } },
    { TAROT_TYPE_HERMIT       , "The Hermit",           0, 0, 9, 0, { "Doubles money", "", "(Max of #5$20#-)", "" } },
    { TAROT_TYPE_WHEEL_FORTUNE, "The Wheel of Fortune", 0, 0, 0, 1, { "#41 in 4#- chance to add", "Foil, Holographic,", "or Polychrome edition", "to a random #5Joker#-" } },
    { TAROT_TYPE_STRENGTH     , "Strength",             1, 2, 1, 1, { "Increases rank of up", "to #52#- selected cards by #51#-", "", "" } },
    { TAROT_TYPE_HANGED_MAN   , "The Hanged Man",       1, 2, 2, 1, { "Destroys up to", "#52#- selected cards", "", "" } },
    { TAROT_TYPE_DEATH        , "Death",                2, 2, 3, 1, { "Select #52#- cards,", "convert the #5left#- card", "into the #5right#- card", "" } },
    { TAROT_TYPE_TEMPERANCE   , "Temperance",           0, 0, 4, 1, { "Gives the total", "sell value of all", "current #5Jokers#-", "(Max of #5$50#-)" } },
    { TAROT_TYPE_DEVIL        , "The Devil",            1, 1, 5, 1, { "Enhances #51#- selected", "card into a #5Gold Card#-", "", "" } },
    { TAROT_TYPE_TOWER        , "The Tower",            1, 1, 6, 1, { "Enhances #51#- selected", "card into a #5Stone Card#-", "", "" } },
    { TAROT_TYPE_STAR         , "The Star",             1, 3, 7, 1, { "Converts up to #53#-", "selected cards", "to #5Diamonds#-", "" } },
    { TAROT_TYPE_MOON         , "The Moon",             1, 3, 8, 1, { "Converts up to #53#-", "selected cards", "to #5Clubs#-", "" } },
    { TAROT_TYPE_SUN          , "The Sun",              1, 3, 9, 1, { "Converts up to #53#-", "selected cards", "to #5Hearts#-", "" } },
    { TAROT_TYPE_JUDGEMENT    , "Judgement",            0, 0, 0, 2, { "Creates a random", "#5Joker#- card", "", "" } },
    { TAROT_TYPE_WORLD        , "The World",            1, 3, 1, 2, { "Converts up to #53#-", "selected cards", "to #5Spades#-", "" } }
};

// u, v = Tarots.png grid position (game.lua P_CENTERS pos); text from en-us.lua
struct SpectralType g_spectral_types[SPECTRAL_TYPE_COUNT] = {
    { SPECTRAL_TYPE_FAMILIAR   , "Familiar",    0, 4, { "Destroy #51#- random card", "in your hand, add #53#-", "random #5Enhanced face", "#5cards#- to your hand" } },
    { SPECTRAL_TYPE_GRIM       , "Grim",        1, 4, { "Destroy #51#- random card", "in your hand, add #52#-", "random #5Enhanced Aces#-", "to your hand" } },
    { SPECTRAL_TYPE_INCANTATION, "Incantation", 2, 4, { "Destroy #51#- random card", "in your hand, add #54#-", "random #5Enhanced numbered", "#5cards#- to your hand" } },
    { SPECTRAL_TYPE_TALISMAN   , "Talisman",    3, 4, { "Add a #5Gold Seal#-", "to #51#- selected", "card in your hand", "" } },
    { SPECTRAL_TYPE_AURA       , "Aura",        4, 4, { "Add #6Foil#-, #6Holographic#-,", "or #6Polychrome#- effect to", "#51#- selected card in hand", "" } },
    { SPECTRAL_TYPE_WRAITH     , "Wraith",      5, 4, { "Creates a random", "#2Rare#- #5Joker#-,", "sets money to #5$0#-", "" } },
    { SPECTRAL_TYPE_SIGIL      , "Sigil",       6, 4, { "Converts all cards", "in hand to a single", "random #5suit#-", "" } },
    { SPECTRAL_TYPE_OUIJA      , "Ouija",       7, 4, { "Converts all cards", "in hand to a single", "random #5rank#-", "#2-1#- hand size" } },
    { SPECTRAL_TYPE_ECTOPLASM  , "Ectoplasm",   8, 4, { "Add #6Negative#- to", "a random #5Joker,#-", "#2-1#- hand size", "" } },
    { SPECTRAL_TYPE_IMMOLATE   , "Immolate",    9, 4, { "Destroys #55#- random", "cards in hand,", "gain #5$20#-", "" } },
    { SPECTRAL_TYPE_ANKH       , "Ankh",        0, 5, { "Create a copy of a", "random #5Joker#-, destroy", "all other Jokers", "" } },
    { SPECTRAL_TYPE_DEJA_VU    , "Deja Vu",     1, 5, { "Add a #2Red Seal#-", "to #51#- selected", "card in your hand", "" } },
    { SPECTRAL_TYPE_HEX        , "Hex",         2, 5, { "Add #6Polychrome#- to a", "random #5Joker#-, destroy", "all other Jokers", "" } },
    { SPECTRAL_TYPE_TRANCE     , "Trance",      3, 5, { "Add a #3Blue Seal#-", "to #51#- selected", "card in your hand", "" } },
    { SPECTRAL_TYPE_MEDIUM     , "Medium",      4, 5, { "Add a #6Purple Seal#-", "to #51#- selected", "card in your hand", "" } },
    { SPECTRAL_TYPE_CRYPTID    , "Cryptid",     5, 5, { "Create #52#- copies of", "#51#- selected card", "in your hand", "" } },
    { SPECTRAL_TYPE_SOUL       , "The Soul",    2, 2, { "Creates a", "#6Legendary#- Joker", "(Must have room)", "" } },
    { SPECTRAL_TYPE_BLACK_HOLE , "Black Hole",  9, 3, { "Upgrade every", "#6poker hand#-", "by #51#- level", "" } }
};

struct BoosterPackType g_booster_types[BOOSTER_PACK_TYPE_COUNT][BOOSTER_PACK_SIZE_COUNT][BOOSTER_PACK_MAX_IMAGES] = {
    {
        {
            {BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_NORMAL, 0, 0, 6, "Standard Pack", { "Choose 1 of up to 3", "Playing cards to", "add to your deck" }},
            {BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_NORMAL, 1, 1, 6, "Standard Pack", { "Choose 1 of up to 3", "Playing cards to", "add to your deck" }},
            {BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_NORMAL, 2, 2, 6, "Standard Pack", { "Choose 1 of up to 3", "Playing cards to", "add to your deck" }},
            {BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_NORMAL, 3, 3, 6, "Standard Pack", { "Choose 1 of up to 3", "Playing cards to", "add to your deck" }}
        },
        {
            {BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_JUMBO, 0, 0, 7, "Jumbo Standard Pack", { "Choose 1 of up to 5", "Playing cards to", "add to your deck" }},
            {BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_JUMBO, 1, 1, 7, "Jumbo Standard Pack", { "Choose 1 of up to 5", "Playing cards to", "add to your deck" }},
            {BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_JUMBO, 2, 0, 7, "Jumbo Standard Pack", { "Choose 1 of up to 5", "Playing cards to", "add to your deck" }},
            {BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_JUMBO, 3, 1, 7, "Jumbo Standard Pack", { "Choose 1 of up to 5", "Playing cards to", "add to your deck" }}
        },
        {
            {BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_MEGA, 0, 2, 7, "Mega Standard Pack", { "Choose 2 of up to 5", "Playing cards to", "add to your deck" }},
            {BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_MEGA, 1, 3, 7, "Mega Standard Pack", { "Choose 2 of up to 5", "Playing cards to", "add to your deck" }},
            {BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_MEGA, 2, 2, 7, "Mega Standard Pack", { "Choose 2 of up to 5", "Playing cards to", "add to your deck" }},
            {BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_MEGA, 3, 3, 7, "Mega Standard Pack", { "Choose 2 of up to 5", "Playing cards to", "add to your deck" }}
        }
    },
    {
        {
            {BOOSTER_PACK_TYPE_ARCANA, BOOSTER_PACK_SIZE_NORMAL, 0, 0, 0, "Arcana Pack", { "Choose #51#- of up", "to #53#- #6Tarot#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_ARCANA, BOOSTER_PACK_SIZE_NORMAL, 1, 1, 0, "Arcana Pack", { "Choose #51#- of up", "to #53#- #6Tarot#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_ARCANA, BOOSTER_PACK_SIZE_NORMAL, 2, 2, 0, "Arcana Pack", { "Choose #51#- of up", "to #53#- #6Tarot#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_ARCANA, BOOSTER_PACK_SIZE_NORMAL, 3, 3, 0, "Arcana Pack", { "Choose #51#- of up", "to #53#- #6Tarot#- cards", "to be used immediately" }}
        },
        {
            {BOOSTER_PACK_TYPE_ARCANA, BOOSTER_PACK_SIZE_JUMBO, 0, 0, 2, "Jumbo Arcana Pack", { "Choose #51#- of up", "to #55#- #6Tarot#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_ARCANA, BOOSTER_PACK_SIZE_JUMBO, 1, 1, 2, "Jumbo Arcana Pack", { "Choose #51#- of up", "to #55#- #6Tarot#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_ARCANA, BOOSTER_PACK_SIZE_JUMBO, 2, 0, 2, "Jumbo Arcana Pack", { "Choose #51#- of up", "to #55#- #6Tarot#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_ARCANA, BOOSTER_PACK_SIZE_JUMBO, 3, 1, 2, "Jumbo Arcana Pack", { "Choose #51#- of up", "to #55#- #6Tarot#- cards", "to be used immediately" }}
        },
        {
            {BOOSTER_PACK_TYPE_ARCANA, BOOSTER_PACK_SIZE_MEGA, 0, 2, 2, "Mega Arcana Pack", { "Choose #52#- of up", "to #55#- #6Tarot#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_ARCANA, BOOSTER_PACK_SIZE_MEGA, 1, 3, 2, "Mega Arcana Pack", { "Choose #52#- of up", "to #55#- #6Tarot#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_ARCANA, BOOSTER_PACK_SIZE_MEGA, 2, 2, 2, "Mega Arcana Pack", { "Choose #52#- of up", "to #55#- #6Tarot#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_ARCANA, BOOSTER_PACK_SIZE_MEGA, 3, 3, 2, "Mega Arcana Pack", { "Choose #52#- of up", "to #55#- #6Tarot#- cards", "to be used immediately" }}
        }
    },
    {
        {
            {BOOSTER_PACK_TYPE_CELESTIAL, BOOSTER_PACK_SIZE_NORMAL, 0, 0, 1, "Celestial Pack", { "Choose #51#- of up", "to #53#- #7Planet#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_CELESTIAL, BOOSTER_PACK_SIZE_NORMAL, 1, 1, 1, "Celestial Pack", { "Choose #51#- of up", "to #53#- #7Planet#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_CELESTIAL, BOOSTER_PACK_SIZE_NORMAL, 2, 2, 1, "Celestial Pack", { "Choose #51#- of up", "to #53#- #7Planet#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_CELESTIAL, BOOSTER_PACK_SIZE_NORMAL, 3, 3, 1, "Celestial Pack", { "Choose #51#- of up", "to #53#- #7Planet#- cards", "to be used immediately" }}
        },
        {
            {BOOSTER_PACK_TYPE_CELESTIAL, BOOSTER_PACK_SIZE_JUMBO, 0, 0, 3, "Jumbo Celestial Pack", { "Choose #51#- of up", "to #55#- #7Planet#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_CELESTIAL, BOOSTER_PACK_SIZE_JUMBO, 1, 1, 3, "Jumbo Celestial Pack", { "Choose #51#- of up", "to #55#- #7Planet#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_CELESTIAL, BOOSTER_PACK_SIZE_JUMBO, 2, 0, 3, "Jumbo Celestial Pack", { "Choose #51#- of up", "to #55#- #7Planet#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_CELESTIAL, BOOSTER_PACK_SIZE_JUMBO, 3, 1, 3, "Jumbo Celestial Pack", { "Choose #51#- of up", "to #55#- #7Planet#- cards", "to be used immediately" }}
        },
        {
            {BOOSTER_PACK_TYPE_CELESTIAL, BOOSTER_PACK_SIZE_MEGA, 0, 2, 3, "Mega Celestial Pack", { "Choose #52#- of up", "to #55#- #7Planet#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_CELESTIAL, BOOSTER_PACK_SIZE_MEGA, 1, 3, 3, "Mega Celestial Pack", { "Choose #52#- of up", "to #55#- #7Planet#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_CELESTIAL, BOOSTER_PACK_SIZE_MEGA, 2, 2, 3, "Mega Celestial Pack", { "Choose #52#- of up", "to #55#- #7Planet#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_CELESTIAL, BOOSTER_PACK_SIZE_MEGA, 3, 3, 3, "Mega Celestial Pack", { "Choose #52#- of up", "to #55#- #7Planet#- cards", "to be used immediately" }}
        }
    },
    {
        {
            {BOOSTER_PACK_TYPE_BUFFOON, BOOSTER_PACK_SIZE_NORMAL, 0, 0, 8, "Buffoon Pack", { "Choose #51#- of up", "to #52#- Joker cards", "" }},
            {BOOSTER_PACK_TYPE_BUFFOON, BOOSTER_PACK_SIZE_NORMAL, 1, 1, 8, "Buffoon Pack", { "Choose #51#- of up", "to #52#- Joker cards", "" }},
            {BOOSTER_PACK_TYPE_BUFFOON, BOOSTER_PACK_SIZE_NORMAL, 2, 0, 8, "Buffoon Pack", { "Choose #51#- of up", "to #52#- Joker cards", "" }},
            {BOOSTER_PACK_TYPE_BUFFOON, BOOSTER_PACK_SIZE_NORMAL, 3, 1, 8, "Buffoon Pack", { "Choose #51#- of up", "to #52#- Joker cards", "" }}
        },
        {
            {BOOSTER_PACK_TYPE_BUFFOON, BOOSTER_PACK_SIZE_JUMBO, 0, 2, 8, "Jumbo Buffoon Pack", { "Choose #51#- of up", "to #54#- Joker cards", "" }},
            {BOOSTER_PACK_TYPE_BUFFOON, BOOSTER_PACK_SIZE_JUMBO, 1, 2, 8, "Jumbo Buffoon Pack", { "Choose #51#- of up", "to #54#- Joker cards", "" }},
            {BOOSTER_PACK_TYPE_BUFFOON, BOOSTER_PACK_SIZE_JUMBO, 2, 2, 8, "Jumbo Buffoon Pack", { "Choose #51#- of up", "to #54#- Joker cards", "" }},
            {BOOSTER_PACK_TYPE_BUFFOON, BOOSTER_PACK_SIZE_JUMBO, 3, 2, 8, "Jumbo Buffoon Pack", { "Choose #51#- of up", "to #54#- Joker cards", "" }}
        },
        {
            {BOOSTER_PACK_TYPE_BUFFOON, BOOSTER_PACK_SIZE_MEGA, 0, 3, 8, "Mega Buffoon Pack", { "Choose #52#- of up", "to #54#- Joker cards", "" }},
            {BOOSTER_PACK_TYPE_BUFFOON, BOOSTER_PACK_SIZE_MEGA, 1, 3, 8, "Mega Buffoon Pack", { "Choose #52#- of up", "to #54#- Joker cards", "" }},
            {BOOSTER_PACK_TYPE_BUFFOON, BOOSTER_PACK_SIZE_MEGA, 2, 3, 8, "Mega Buffoon Pack", { "Choose #52#- of up", "to #54#- Joker cards", "" }},
            {BOOSTER_PACK_TYPE_BUFFOON, BOOSTER_PACK_SIZE_MEGA, 3, 3, 8, "Mega Buffoon Pack", { "Choose #52#- of up", "to #54#- Joker cards", "" }}
        }
    },
    {
        {
            {BOOSTER_PACK_TYPE_SPECTRAL, BOOSTER_PACK_SIZE_NORMAL, 0, 0, 4, "Spectral Pack", { "Choose #51#- of up", "to #52#- #3Spectral#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_SPECTRAL, BOOSTER_PACK_SIZE_NORMAL, 1, 1, 4, "Spectral Pack", { "Choose #51#- of up", "to #52#- #3Spectral#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_SPECTRAL, BOOSTER_PACK_SIZE_NORMAL, 2, 0, 4, "Spectral Pack", { "Choose #51#- of up", "to #52#- #3Spectral#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_SPECTRAL, BOOSTER_PACK_SIZE_NORMAL, 3, 1, 4, "Spectral Pack", { "Choose #51#- of up", "to #52#- #3Spectral#- cards", "to be used immediately" }}
        },
        {
            {BOOSTER_PACK_TYPE_SPECTRAL, BOOSTER_PACK_SIZE_JUMBO, 0, 2, 4, "Jumbo Spectral Pack", { "Choose #51#- of up", "to #54#- #3Spectral#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_SPECTRAL, BOOSTER_PACK_SIZE_JUMBO, 1, 2, 4, "Jumbo Spectral Pack", { "Choose #51#- of up", "to #54#- #3Spectral#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_SPECTRAL, BOOSTER_PACK_SIZE_JUMBO, 2, 2, 4, "Jumbo Spectral Pack", { "Choose #51#- of up", "to #54#- #3Spectral#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_SPECTRAL, BOOSTER_PACK_SIZE_JUMBO, 3, 2, 4, "Jumbo Spectral Pack", { "Choose #51#- of up", "to #54#- #3Spectral#- cards", "to be used immediately" }}
        },
        {
            {BOOSTER_PACK_TYPE_SPECTRAL, BOOSTER_PACK_SIZE_MEGA, 0, 3, 4, "Mega Spectral Pack", { "Choose #52#- of up", "to #54#- #3Spectral#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_SPECTRAL, BOOSTER_PACK_SIZE_MEGA, 1, 3, 4, "Mega Spectral Pack", { "Choose #52#- of up", "to #54#- #3Spectral#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_SPECTRAL, BOOSTER_PACK_SIZE_MEGA, 2, 3, 4, "Mega Spectral Pack", { "Choose #52#- of up", "to #54#- #3Spectral#- cards", "to be used immediately" }},
            {BOOSTER_PACK_TYPE_SPECTRAL, BOOSTER_PACK_SIZE_MEGA, 3, 3, 4, "Mega Spectral Pack", { "Choose #52#- of up", "to #54#- #3Spectral#- cards", "to be used immediately" }}
        }
    }
};

struct BlindType g_blind_types[GAME_BLIND_TYPE_COUNT] = {
    { GAME_BLIND_SMALL,         "Small Blind",      { "", },                                                    3, 1.0f, false, false, -1,  -1, 0xFFAD6800, 0, 0  },
    { GAME_BLIND_LARGE,         "Big Blind",        { "", },                                                    4, 1.5f, false, false, -1,  -1, 0xFF006CA5, 0, 1  },
    { GAME_BLIND_OX,            "The Ox",           { "Playing a #1#", "sets money to $0",                 },   5, 2.0f, true,  false,  6,  10, 0xFF085BB9, 0, 2  },
    { GAME_BLIND_HOOK,          "The Hook",         { "Discards 2 random", "cards per hand played",        },   5, 2.0f, true,  false,  1,  10, 0xFF2440A8, 0, 7  },
    { GAME_BLIND_MOUTH,         "The Mouth",        { "Play only 1 hand", "type this round",               },   5, 2.0f, true,  false,  2,  10, 0xFF8E71AE, 0, 18 },
    { GAME_BLIND_FISH,          "The Fish",         { "Cards drawn face down", "after each hand played",   },   5, 2.0f, true,  false,  2,  10, 0xFFBD853E, 0, 5  },
    { GAME_BLIND_CLUB,          "The Club",         { "All Club cards", "are debuffed",                    },   5, 2.0f, true,  false,  1,  10, 0xFF92CBB9, 0, 4  },
    { GAME_BLIND_MANACLE,       "The Manacle",      { "-1 Hand Size",                                      },   5, 2.0f, true,  false,  1,  10, 0xFF575757, 0, 8  },
    { GAME_BLIND_TOOTH,         "The Tooth",        { "Lose $1 per", "card played",                        },   5, 2.0f, true,  false,  3,  10, 0xFF2D2DB5, 0, 22 },
    { GAME_BLIND_WALL,          "The Wall",         { "Extra large blind",                                 },   5, 4.0f, true,  false,  2,  10, 0xFFA5598A, 0, 9  },
    { GAME_BLIND_HOUSE,         "The House",        { "First hand is", "drawn face down",                  },   5, 2.0f, true,  false,  2,  10, 0xFFA88651, 0, 3  },
    { GAME_BLIND_MARK,          "The Mark",         { "All face cards are", "drawn face down",             },   5, 2.0f, true,  false,  2,  10, 0xFF47386A, 0, 23 },
    { GAME_BLIND_CERULEAN_BELL, "Cerulean Bell",    { "Forces 1 card to", "always be selected",            },   8, 2.0f, true,  true,   10, 10, 0xFFFD9C00, 0, 26 },
    { GAME_BLIND_WHEEL,         "The Wheel",        { "1 in 7 cards get", "drawn face down",               },   5, 2.0f, true,  false,  2,  10, 0xFF7CBF50, 0, 10 },
    { GAME_BLIND_ARM,           "The Arm",          { "Decrease level of", "played poker hand",            },   5, 2.0f, true,  false,  2,  10, 0xFFF36568, 0, 11 },
    { GAME_BLIND_PSYCHIC,       "The Psychic",      { "Must play 5 cards",                                 },   5, 2.0f, true,  false,  1,  10, 0xFF3CC0EF, 0, 12 },
    { GAME_BLIND_GOAD,          "The Goad",         { "All Spade cards", "are debuffed",                   },   5, 2.0f, true,  false,  1,  10, 0xFF965CB9, 0, 13 },
    { GAME_BLIND_WATER,         "The Water",        { "Start with", "0 discards",                          },   5, 2.0f, true,  false,  2,  10, 0xFFEBE0C6, 0, 14 },
    { GAME_BLIND_EYE,           "The Eye",          { "No repeat hand", "types this round",                },   5, 2.0f, true,  false,  3,  10, 0xFFE4714B, 0, 17 },
    { GAME_BLIND_PLANT,         "The Plant",        { "All face cards", "are debuffed",                    },   5, 2.0f, true,  false,  4,  10, 0xFF849270, 0, 19 },
    { GAME_BLIND_NEEDLE,        "The Needle",       { "Play only 1 hand",                                  },   5, 1.0f, true,  false,  2,  10, 0xFF316E5C, 0, 20 },
    { GAME_BLIND_HEAD,          "The Head",         { "All Heart cards", "are debuffed",                   },   5, 2.0f, true,  false,  1,  10, 0xFFB49DAC, 0, 21 },
    { GAME_BLIND_VERDANT_LEAF,  "Verdant Leaf",     { "All cards debuffed", "until 1 Joker sold",          },   8, 2.0f, true,  true,   10, 10, 0xFF86A756, 0, 28 },
    { GAME_BLIND_VIOLET_VESSEL, "Violet Vessel",    { "Very large blind",                                  },   8, 6.0f, true,  true,   10, 10, 0xFFE1718A, 0, 29 },
    { GAME_BLIND_WINDOW,        "The Window",       { "All Diamond cards", "are debuffed",                 },   5, 2.0f, true,  false,  1,  10, 0xFF95A2A9, 0, 6  },
    { GAME_BLIND_SERPENT,       "The Serpent",      { "After Play or Discard,", "always draw 3 cards",     },   5, 2.0f, true,  false,  5,  10, 0xFF4F9A43, 0, 15 },
    { GAME_BLIND_PILLAR,        "The Pillar",       { "Cards played previously", "this Ante are debuffed", },   5, 2.0f, true,  false,  1,  10, 0xFF52677E, 0, 16 },
    { GAME_BLIND_FLINT,         "The Flint",        { "Base Chips and", "Mult are halved",                 },   5, 2.0f, true,  false,  2,  10, 0xFF2F6AE5, 0, 24 },
    { GAME_BLIND_AMBER_ACORN,   "Amber Acorn",      { "Flips and shuffles", "all Joker cards",             },   8, 2.0f, true,  true,   10, 10, 0xFF00A2FD, 0, 27 },
    { GAME_BLIND_CRIMSON_HEART, "Crimson Heart",    { "One random Joker", "disabled every hand",           },   8, 2.0f, true,  true,   10, 10, 0xFF3232AC, 0, 25 },
};

double g_booster_packs_weights[BOOSTER_PACK_TYPE_COUNT][BOOSTER_PACK_SIZE_COUNT] = {
    // BOOSTER_PACK_SIZE_NORMAL, BOOSTER_PACK_SIZE_JUMBO, BOOSTER_PACK_SIZE_MEGA
    {4, 2, 0.5},        // BOOSTER_PACK_TYPE_STANDARD
    {4, 2, 0.5},        // BOOSTER_PACK_TYPE_ARCANA
    {4, 2, 0.5},        // BOOSTER_PACK_TYPE_CELESTIAL
    {1.2, 0.6, 0.15},   // BOOSTER_PACK_TYPE_BUFFOON
    {0.6, 0.3, 0.07}    // BOOSTER_PACK_TYPE_SPECTRAL
};

double g_booster_packs_weights_total = 0.0;

const char *g_enhancement_names[CARD_ENHANCEMENT_COUNT] = {
    "None",
    "Bonus Card",
    "Mult Card",
    "Wild Card",
    "Glass Card",
    "Steel Card",
    "Stone Card",
    "Gold Card",
    "Lucky Card"
};

const char *g_enhancement_hint[CARD_ENHANCEMENT_COUNT] = {
    "",
    "#d#1Bonus Card#-",
    "#d#1Mult Card#-",
    "#d#1Wild Card#-",
    "#d#1Glass Card#-",
    "#d#1Steel Card#-",
    "#d#1Stone Card#-",
    "#d#1Gold Card#-",
    "#d#1Lucky Card#-"
};

const char *g_edition_names[CARD_EDITION_COUNT] = {
    "Base",
    "Foil",
    "Holographic",
    "Polychrome",
    "Negative"
};

const char *g_edition_hint[CARD_EDITION_COUNT] = {
    "",
    "#d#1Foil#- (#3+50#- Chips)",
    "#d#1Holographic#- (#2+10#- Mult)",
    "#d#1Polychrome#- (#1#cx1.5#- Mult)",
    "#d#1Negative#-"
};

const char *g_rarity_hint[JOKER_RARITY_COUNT] = {
    "#e#1Common#-",
    "#f#1Uncommon#-",
    "#g#1Rare#-",
    "#d#1Legendary#-"
};

const char *g_short_rank_name[CARD_RANK_COUNT] = {
    "2",
    "3",
    "4",
    "5",
    "6",
    "7",
    "8",
    "9",
    "10",
    "J",
    "Q",
    "K",
    "A"
};

double game_get_ante_base_score()
{
    return stake_ante_base_score(g_game_state.ante_score_scaling, g_game_state.ante) * deck_ante_scaling(&g_game_state);
}

void game_init_joker(struct Joker *joker)
{
    joker->param1 = 0;
    joker->param2 = 0;
    joker->debuffed = false;
    joker->face_down = false;
    joker->value = g_joker_types[joker->type].value;
    game_init_draw_object(&(joker->draw));
    switch(joker->type)
    {
        case JOKER_TYPE_LOYALTY_CARD:
            joker->param1 = 5;
            break;
        case JOKER_TYPE_POPCORN:
            joker->param1 = 5;
            break;
        case JOKER_TYPE_ANCIENT_JOKER:
            joker->param1 = game_util_rand(0, 3);
            break;
        case JOKER_TYPE_TO_DO_LIST:
            joker->param1 = game_util_get_random_poker_hand();
            break;
        case JOKER_TYPE_RUNNER:
            // 1.0.1f: starts at +0, gains +15 per Straight
            joker->param1 = 0;
            break;
        case JOKER_TYPE_SQUARE_JOKER:
            // 1.0.1f: starts at +0, gains +4 per 4-card hand
            joker->param1 = 0;
            break;
        case JOKER_TYPE_WEE_JOKER:
            // 1.0.1f: starts at +0, gains +8 per scored 2
            joker->param1 = 0;
            break;
        case JOKER_TYPE_CASTLE:
            joker->param1 = 0;
            joker->param2 = joker_castle_pick_suit(&g_game_state.full_deck);
            break;
        case JOKER_TYPE_YORICK:
            // X1 more every 23 discarded cards
            joker->param1 = 100;
            joker->param2 = 23;
            break;
        case JOKER_TYPE_THROWBACK:
            joker->param1 = tag_throwback_mult_x100(g_game_state.skips);
            break;
        case JOKER_TYPE_CONSTELLATION:
        case JOKER_TYPE_VAMPIRE:
        case JOKER_TYPE_HOLOGRAM:
        case JOKER_TYPE_OBELISK:
        case JOKER_TYPE_MADNESS:
        case JOKER_TYPE_GLASS_JOKER:
        case JOKER_TYPE_CAMPFIRE:
        case JOKER_TYPE_HIT_THE_ROAD:
        case JOKER_TYPE_LUCKY_CAT:
        case JOKER_TYPE_CANIO:
            // X-mult params are stored x100; all of these start at X1
            joker->param1 = 100;
            break;
        case JOKER_TYPE_THE_IDOL:
            // packs the starting rank/suit (changes every round)
            joker->param1 = rng_range(RNG_STREAM_OTHER, 0, 12) * 4 + rng_range(RNG_STREAM_OTHER, 0, 3);
            break;
        case JOKER_TYPE_MAIL_IN_REBATE:
            joker->param1 = joker_mail_in_rebate_pick_rank(&g_game_state.full_deck);
            break;
        case JOKER_TYPE_SELTZER:
            // "Retrigger all cards played for the next 10 hands"
            joker->param1 = 10;
            break;
        case JOKER_TYPE_ICE_CREAM:
            joker->param1 = 20;
            break;
        case JOKER_TYPE_ROCKET:
            joker->param1 = 1;
            break;
        case JOKER_TYPE_GREEN_JOKER:
        case JOKER_TYPE_FLASH_CARD:
            joker->param1 = 0;
            break;
        case JOKER_TYPE_RAMEN:
            // Starts at X2 Mult (stored x100), loses X0.01 per card discarded
            joker->param1 = 200;
            break;
        case JOKER_TYPE_TURTLE_BEAN:
            // Starts at +5 hand size, reduces by 1 each round
            joker->param1 = 5;
            break;
        default:
            break;
    }
}

double game_get_current_blind_score()
{
    return blind_effective_score(&g_game_state, game_get_ante_base_score());
}

void game_set_card_name(struct Card *card, char *name)
{
    char rank[10];

    if (card->enhancement == CARD_ENHANCEMENT_STONE)
    {
        strcpy(name, "Stone Card");
        return;
    }

    switch (card->rank)
    {
        case CARD_RANK_JACK:
            strcpy(rank, "Jack");
            break;
        case CARD_RANK_QUEEN:
            strcpy(rank, "Queen");
            break;
        case CARD_RANK_KING:
            strcpy(rank, "King");
            break;
        case CARD_RANK_ACE:
            strcpy(rank, "Ace");
            break;
        default:
            sprintf(rank, "%d", card->rank + 2);
    }

    char suit[10];

    switch (card->suit)
    {
        case CARD_SUIT_HEARTS:
            strcpy(suit, "Hearts");
            break;
        case CARD_SUIT_DIAMONDS:
            strcpy(suit, "Diamonds");
            break;
        case CARD_SUIT_CLUBS:
            strcpy(suit, "Clubs");
            break;
        case CARD_SUIT_SPADES:
            strcpy(suit, "Spades");
            break;
    }

    sprintf(name, "%s of %s", rank, suit);
}

// Get selected cards poker hand
//
// cards -> Array of card pointers to get the poker hand from
// card_count -> Length of the array of card pointers
// scoring_cards -> Array of indexes, used as an output
// scoring_cards_count -> Length of the array of indexes, used as an output

int game_get_selected_poker_hand(struct Card *cards[], int card_count, int scoring_cards[], int *scoring_cards_count)
{
    // Vanilla evaluation lives in core/hands.c; flags come from run jokers
    struct HandEvalFlags flags;
    flags.four_fingers = game_util_has_joker_type(JOKER_TYPE_FOUR_FINGERS);
    flags.shortcut = game_util_has_joker_type(JOKER_TYPE_SHORTCUT);
    flags.smeared = game_util_has_joker_type(JOKER_TYPE_SMEARED_JOKER);
    flags.splash = game_util_has_joker_type(JOKER_TYPE_SPLASH);

    struct HandEval eval;
    int poker_hand = hands_evaluate(cards, card_count, &flags, &eval);

    *scoring_cards_count = hands_get_scoring_cards(&eval, poker_hand, cards, card_count, &flags, scoring_cards);

    return poker_hand;
}

void game_discard_card(int i)
{
    for(int j = i+1; j < g_game_state.hand.card_count; j++)
    {
        g_game_state.hand.cards[j - 1] = g_game_state.hand.cards[j];
    }

    g_game_state.hand.card_count--;
}

void game_set_card_hand_positions()
{
    // set cards positions in hand
    for(int i = 0; i < g_game_state.hand.card_count; i++)
    {
        g_game_state.hand.cards[i]->draw.initial_x = g_game_state.hand.cards[i]->draw.final_x = g_game_state.hand.cards[i]->draw.x = DRAW_HAND_X - (CARD_WIDTH / 2.0f) + (i + 1) * DRAW_HAND_WIDTH / ((float)g_game_state.hand.card_count + 1.0f);
        g_game_state.hand.cards[i]->draw.initial_y = g_game_state.hand.cards[i]->draw.final_y = g_game_state.hand.cards[i]->draw.y = g_game_state.hand.cards[i]->selected ? game_get_hand_y() - 10.0f : game_get_hand_y();
    }
}

bool game_buy_booster()
{
    if (!game_util_can_buy(game_util_get_shop_booster_buy_price(g_game_state.highlighted_item)))
    {
        audio_play_sfx(SFX_CANCEL, 1.0f);
        return false;
    }
    audio_play_sfx(SFX_COIN2, 1.0f);
    automated_event_push(AUTOMATED_EVENT_OPEN_BOOSTER, 1, 0);
    return true;
}

static void game_shop_populate_single_slot(int i, int excluded_joker_types[], int *excluded_joker_types_count,
                                           int excluded_tarots[], int *excluded_tarots_count,
                                           int excluded_planets[], int *excluded_planets_count,
                                           int excluded_spectrals[], int *excluded_spectrals_count);

void game_set_shop_item_position();

bool game_buy_voucher()
{
    int slot = g_game_state.highlighted_item;
    if (slot < 0 || slot >= g_game_state.shop.total_vouchers) return false;
    if (!g_game_state.shop.vouchers[slot].available) return false;

    int prev_total_items = g_game_state.shop.total_items;
    if (!voucher_buy_from_shop(&g_game_state, slot, game_util_has_joker_type(JOKER_TYPE_CREDIT_CARD)))
    {
        audio_play_sfx(SFX_CANCEL, 1.0f);
        return false;
    }
    audio_play_sfx(SFX_OTHER1, 1.0f);

    // Overstock / Overstock Plus: immediately stock the newly added shop card slot
    if (g_game_state.shop.total_items > prev_total_items)
    {
        int excluded_jokers[200], excluded_jokers_n = 0;
        int excluded_tarots[200], excluded_tarots_n = 0;
        int excluded_planets[200], excluded_planets_n = 0;
        int excluded_spectrals[200], excluded_spectrals_n = 0;
        for (int j = 0; j < g_game_state.jokers.joker_count; j++)
            excluded_jokers[excluded_jokers_n++] = g_game_state.jokers.jokers[j].type;
        for (int j = 0; j < g_game_state.consumables.item_count; j++)
        {
            if (g_game_state.consumables.items[j].type == ITEM_TYPE_TAROT)
                excluded_tarots[excluded_tarots_n++] = g_game_state.consumables.items[j].tarot.type;
            else if (g_game_state.consumables.items[j].type == ITEM_TYPE_PLANET)
                excluded_planets[excluded_planets_n++] = g_game_state.consumables.items[j].planet.type;
            else if (g_game_state.consumables.items[j].type == ITEM_TYPE_SPECTRAL)
                excluded_spectrals[excluded_spectrals_n++] = g_game_state.consumables.items[j].spectral.type;
        }
        for (int s = prev_total_items; s < g_game_state.shop.total_items; s++)
        {
            game_shop_populate_single_slot(s, excluded_jokers, &excluded_jokers_n,
                                           excluded_tarots, &excluded_tarots_n,
                                           excluded_planets, &excluded_planets_n,
                                           excluded_spectrals, &excluded_spectrals_n);
            g_game_state.shop.item_count++;
        }
        game_set_shop_item_position();
    }

    if (g_game_state.shop.voucher_count > 0)
    {
        g_game_state.highlighted_item = game_util_get_first_shop_voucher_index();
    }
    else
    {
        g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
        g_game_state.highlighted_item = 0;
    }

    return true;
}

bool game_reroll_boss_blind()
{
    bool rerolled = voucher_reroll_boss(&g_game_state, g_blind_types, game_util_has_joker_type(JOKER_TYPE_CREDIT_CARD));
    audio_play_sfx(rerolled ? SFX_COIN2 : SFX_CANCEL, 1.0f);
    return rerolled;
}

static bool game_open_next_pending_tag_pack()
{
    int p_type = 0, p_size = 0;
    if (!tag_pop_pending_pack(&g_game_state, &p_type, &p_size)) return false;
    g_game_state.in_tag_pack = true;
    automated_event_push(AUTOMATED_EVENT_OPEN_BOOSTER, 3, 1, p_type, p_size);
    return true;
}

void game_finish_booster_pack()
{
    int needed = g_game_state.shop.opened_booster.size == BOOSTER_PACK_SIZE_MEGA ? 2 : 1;
    int picked = g_game_state.shop.booster_total_items - g_game_state.shop.booster_item_count;
    if (g_game_state.shop.booster_total_items > 0 && picked < needed)
    {
        // Red Card: +3 Mult when any Booster Pack is skipped (not Blueprint-copied)
        for (int i = 0; i < g_game_state.jokers.joker_count; i++)
        {
            if (game_util_get_real_joker_type(i) == JOKER_TYPE_RED_CARD &&
                !g_game_state.jokers.jokers[i].debuffed)
            {
                g_game_state.jokers.jokers[i].param1 += 3;
                event_add_pop_joker(i, 20);
                event_add_show_text_joker(i, SCORE_NUMBER_TEXT_RED, "+3 Mult", 25);
            }
        }
    }

    if (game_open_next_pending_tag_pack()) return;

    g_game_state.highlighted_item = 0;
    if (g_game_state.in_tag_pack)
    {
        g_game_state.in_tag_pack = false;
        g_game_state.stage = GAME_STAGE_BLINDS;
        g_game_state.sub_stage = GAME_SUBSTAGE_BLINDS_DEFAULT;
        g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
    }
    else
    {
        game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
    }
}

bool game_skip_blind()
{
    struct TagActionResult res;
    if (!tag_skip_blind(&g_game_state, g_blind_types, &res))
    {
        audio_play_sfx(SFX_CANCEL, 1.0f);
        return false;
    }
    audio_play_sfx(SFX_OTHER1, 1.0f);

    // Throwback: X0.25 Mult for each Blind skipped this run (not Blueprint-copied)
    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
    {
        if (game_util_get_real_joker_type(i) == JOKER_TYPE_THROWBACK &&
            !g_game_state.jokers.jokers[i].debuffed)
        {
            char msg[24];
            snprintf(msg, sizeof(msg), "X%g Mult", (double)tag_throwback_mult_x100(g_game_state.skips) / 100.0);
            event_add_pop_joker(i, 20);
            event_add_show_text_joker(i, SCORE_NUMBER_TEXT_RED, msg, 25);
        }
    }

    if (res.top_up_jokers_to_create > 0)
    {
        int excluded[200];
        int excluded_n = 0;
        for (int i = 0; i < g_game_state.jokers.joker_count && excluded_n < 200; i++)
        {
            excluded[excluded_n++] = g_game_state.jokers.jokers[i].type;
        }
        for (int c = 0; c < res.top_up_jokers_to_create; c++)
        {
            if (!game_util_has_room_in_jokers()) break;
            int jtype = game_util_get_new_joker_type(excluded, excluded_n, true);
            game_add_new_joker(jtype);
            if (excluded_n < 200) excluded[excluded_n++] = jtype;
        }
        game_set_initial_final_joker_position();
        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, 0, 0, 0, 10);
    }

    game_open_next_pending_tag_pack();
    return true;
}

float g_hand_y = DRAW_HAND_Y;

void game_set_hand_y(float y)
{
    g_hand_y = y;
}

float game_get_hand_y()
{
    return g_hand_y;
}

void game_set_initial_position(struct DrawObject *draw)
{
    draw->initial_x = draw->x;
    draw->initial_y = draw->y;
}

void game_set_card_hand_initial_positions()
{
    // set cards positions in hand
    for(int i = 0; i < g_game_state.hand.card_count; i++)
    {
        g_game_state.hand.cards[i]->draw.initial_x = g_game_state.hand.cards[i]->draw.x;
        g_game_state.hand.cards[i]->draw.initial_y = g_game_state.hand.cards[i]->draw.y;
    }
}

void game_set_card_hand_final_positions()
{
    // set cards positions in hand
    for(int i = 0; i < g_game_state.hand.card_count; i++)
    {
        g_game_state.hand.cards[i]->draw.final_x = DRAW_HAND_X - (CARD_WIDTH / 2.0f) + (i + 1) * DRAW_HAND_WIDTH / ((float)g_game_state.hand.card_count + 1.0f);
        g_game_state.hand.cards[i]->draw.final_y = g_game_state.hand.cards[i]->selected ? game_get_hand_y() - 10.0f : game_get_hand_y();
    }
}

void game_draw_card_into_hand()
{
    if (g_game_state.current_deck.card_count == 0) return;

    // one fan sound per dealt batch: cards of a batch arrive less than 30 frames apart
    static uint32_t last_deal_frame = 0;
    if (g_game_counter - last_deal_frame > 30) audio_play_sfx(SFX_CARD_FAN, 1.0f);
    last_deal_frame = g_game_counter;

    struct Card *card = g_game_state.current_deck.cards[g_game_state.current_deck.card_count - 1];
    g_game_state.hand.cards[g_game_state.hand.card_count] = card;
    card->selected = false;
    card->face_down = (g_game_state.stage == GAME_STAGE_INGAME) &&
        blind_stay_flipped(&g_game_state, card,
                           game_util_has_joker_type(JOKER_TYPE_PAREIDOLIA),
                           game_util_get_joker_type_count(JOKER_TYPE_OOPS_ALL_6S));
    // X-ray Vision: 1 in flipped_cards of the cards drawn to hand come face down (roll only when active: keeps other seeds unchanged)
    if (g_game_state.stage == GAME_STAGE_INGAME && challenge_active() != NULL && challenge_active()->flipped_cards > 0 &&
        challenge_flip_card(challenge_active(), rng_double(RNG_STREAM_EVENT, 0.0, 1.0)))
        card->face_down = true;
    card->draw.x = card->draw.initial_x = 400;
    card->draw.y = card->draw.initial_y = 200;
    g_game_state.hand.card_count++;
    g_game_state.current_deck.card_count--;

    // game_set_card_hand_positions();
}

void game_ingame_discard_played_hand()
{
    g_game_state.played_hand.card_count = 0;
}

static bool game_shop_buy_item(bool use_item)
{
    int idx = g_game_state.highlighted_item;
    int price = game_util_get_shop_item_buy_price(idx);

    if (g_game_state.shop.items[idx].type == ITEM_TYPE_JOKER)
    {
        if (g_game_state.shop.items[idx].info.joker.edition != CARD_EDITION_NEGATIVE && !game_util_is_joker_slot_available()) return false;

        if (!game_util_can_buy(price)) return false;

        g_game_state.wealth -= price;
        shop_inflate(&g_game_state);

        if (!use_item) automated_event_set(AUTOMATED_EVENT_BUY_JOKER, 0);

        return true;
    }
    else if (g_game_state.shop.items[idx].type == ITEM_TYPE_PLANET)
    {
        if (!use_item && !game_util_is_consumable_slot_available()) return false;

        if (!game_util_can_buy(price)) return false;

        g_game_state.wealth -= price;
        if (!use_item) shop_inflate(&g_game_state);

        if (!use_item) automated_event_set(AUTOMATED_EVENT_BUY_CONSUMABLE, 0);
        if (use_item) automated_event_set(AUTOMATED_EVENT_USE_PLANET, 0);

        return true;
    }
    else if (g_game_state.shop.items[idx].type == ITEM_TYPE_TAROT)
    {
        if (!use_item && !game_util_is_consumable_slot_available()) return false;

        struct Tarot *tarot = &(g_game_state.shop.items[idx].info.tarot);

        if (!use_item)
        {
            if (!game_util_can_buy(price)) return false;
            g_game_state.wealth -= price;
            shop_inflate(&g_game_state);
            automated_event_set(AUTOMATED_EVENT_BUY_CONSUMABLE, 0);
        }

        if (use_item)
        {
            if (!game_util_can_tarot_be_used(tarot->type)) return false;
            if (!game_util_can_buy(price)) return false;
            g_game_state.wealth -= price;
            automated_event_set(AUTOMATED_EVENT_USE_TAROT, 0);
        }

        return true;
    }
    else if (g_game_state.shop.items[idx].type == ITEM_TYPE_SPECTRAL)
    {
        if (!use_item && !game_util_is_consumable_slot_available()) return false;

        struct Spectral *spectral = &(g_game_state.shop.items[idx].info.spectral);
        if (!game_util_can_buy(price)) return false;

        if (!use_item)
        {
            g_game_state.wealth -= price;
            shop_inflate(&g_game_state);
            automated_event_set(AUTOMATED_EVENT_BUY_CONSUMABLE, 0);
        }
        else
        {
            if (!game_util_can_spectral_be_used(spectral->type)) return false;
            g_game_state.wealth -= price;
            automated_event_set(AUTOMATED_EVENT_USE_TAROT, 0);
        }

        return true;
    }
    else if (g_game_state.shop.items[idx].type == ITEM_TYPE_CARD)
    {
        struct Card *shop_card = &(g_game_state.shop.items[idx].info.card);
        if (!game_util_can_buy(price)) return false;

        struct Card *new_card = game_set_new_card();
        if (new_card == NULL) return false;

        g_game_state.wealth -= price;
        shop_inflate(&g_game_state);
        *new_card = *shop_card;
        new_card->selected = false;
        new_card->debuffed = false;
        new_card->face_down = false;
        new_card->played_this_ante = false;
        new_card->forced_selection = false;
        new_card->perma_debuff = false;
        game_init_draw_object(&new_card->draw);
        game_add_card_to_full_deck(new_card);


        g_game_state.shop.items[idx].available = false;
        g_game_state.shop.item_count--;
        g_game_state.stats.cards_purchased++;

        if (g_game_state.shop.item_count > 0)
        {
            g_game_state.highlighted_item = game_util_get_first_shop_single_index();
        }
        else
        {
            g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
            g_game_state.highlighted_item = 0;
        }

        return true;
    }

    return false;
}

bool game_shop_buy_highlighted_item(bool use_item)
{
    bool bought = game_shop_buy_item(use_item);
    audio_play_sfx(!bought ? SFX_CANCEL : use_item ? SFX_TAROT1 : SFX_COIN2, 1.0f);
    return bought;
}

void game_discard_selected_cards()
{
    if (g_game_state.selected_cards_count > 0 && g_game_state.current_discards > 0)
    {
        audio_play_sfx(SFX_CARD_SLIDE2, 1.0f);
        g_game_state.discards_used_in_round++;

        g_game_state.current_poker_hand = GAME_POKER_HAND_NONE;
        g_game_state.current_base_chips = 0;
        g_game_state.current_base_mult = 0;

        g_game_state.stats.cards_discarded += g_game_state.selected_cards_count;

        automated_event_set(AUTOMATED_EVENT_DISCARD, 0);
        g_game_state.current_discards--;
        g_game_state.wealth -= challenge_discard_cost(challenge_active());   // Golden Needle: may go negative like vanilla
    }
}

void game_set_shop_item_position()
{
    for(int i = 0; i < g_game_state.shop.total_items; i++)
    {
        if (g_game_state.shop.items[i].available)
        {
            struct DrawObject *draw = NULL;
            switch (g_game_state.shop.items[i].type)
            {
                case ITEM_TYPE_JOKER:
                {
                    draw = &(g_game_state.shop.items[i].info.joker.draw);
                    break;
                }
                case ITEM_TYPE_PLANET:
                {
                    draw = &(g_game_state.shop.items[i].info.planet.draw);
                    break;
                }
                case ITEM_TYPE_TAROT:
                {
                    draw = &(g_game_state.shop.items[i].info.tarot.draw);
                    break;
                }
                case ITEM_TYPE_SPECTRAL:
                {
                    draw = &(g_game_state.shop.items[i].info.spectral.draw);
                    break;
                }
                case ITEM_TYPE_CARD:
                {
                    draw = &(g_game_state.shop.items[i].info.card.draw);
                    break;
                }
            }
            game_init_draw_object(draw);
            draw->initial_x = draw->final_x = draw->x = DRAW_SHOP_SINGLE_X - (CARD_WIDTH / 2.0f) + (i + 1) * DRAW_SHOP_SINGLE_WIDTH / ((float)g_game_state.shop.total_items + 1.0f);
            draw->initial_y = draw->final_y = draw->y = DRAW_SHOP_SINGLE_Y;
        }
    }
}

void game_set_shop_booster_position()
{
    for(int i = 0; i < g_game_state.shop.total_boosters; i++)
    {
        if (g_game_state.shop.boosters[i].available)
        {
            struct DrawObject *draw = &(g_game_state.shop.boosters[i].booster.draw);
            game_init_draw_object(draw);
            draw->initial_x = draw->final_x = draw->x = DRAW_SHOP_BOOSTER_X - (BOOSTER_WIDTH / 2.0f) + (i + 1) * DRAW_SHOP_BOOSTER_WIDTH / ((float)g_game_state.shop.total_boosters + 1.0f);
            draw->initial_y = draw->final_y = draw->y = DRAW_SHOP_BOOSTER_Y;
        }
    }
}

void game_set_initial_final_shop_booster_item_position()
{
    for (int i = 0; i < g_game_state.shop.booster_item_count; i++)
    {
        if (g_game_state.shop.booster_items[i].available)
        {
            struct DrawObject *draw = &(g_game_state.shop.booster_items[i].info.joker.draw);
            game_init_draw_object(draw);
            draw->initial_x = draw->final_x = draw->x = game_util_get_item_position(i, g_game_state.shop.booster_item_count, DRAW_BOOSTER_ITEMS_X, DRAW_BOOSTER_ITEMS_WIDTH, CARD_WIDTH);
            draw->initial_y = draw->final_y = draw->y = DRAW_BOOSTER_ITEMS_Y;
        }
    }
}

// Arcana/Celestial pack cards are "soulable": 0.3% to be The Soul / Black Hole
static bool game_init_booster_hidden_spectral(int i, bool soul, bool black_hole)
{
    int type = spectral_roll_hidden(soul, black_hole);
    if (type < 0) return false;

    g_game_state.shop.booster_items[i].type = ITEM_TYPE_SPECTRAL;
    g_game_state.shop.booster_items[i].info.spectral.type = type;
    g_game_state.shop.booster_items[i].info.spectral.edition = CARD_EDITION_BASE;
    return true;
}

void game_util_roll_standard_pack_card(int *enhancement, int *edition, int *seal); // game_util.c (global.h is not mine to edit)
void game_init_booster_items()
{
    switch(g_game_state.shop.opened_booster.type)
    {
        case BOOSTER_PACK_TYPE_ARCANA:
        {
            int excluded_tarots[200];
            int excluded_tarots_count = 0;

            int excluded_spectrals[MAX_ITEM_TYPES];
            int excluded_spectrals_count = 0;
            bool showman = joker_showman_allows_duplicates(g_game_state.jokers.jokers, g_game_state.jokers.joker_count);

            g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 3;
            if (g_game_state.shop.opened_booster.size != BOOSTER_PACK_SIZE_NORMAL) g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 5;
            for(int i = 0; i < g_game_state.shop.booster_item_count; i++)
            {
                g_game_state.shop.booster_items[i].available = true;
                if (game_init_booster_hidden_spectral(i, true, false)) continue;
                if (voucher_omen_globe_roll(&g_game_state))
                {
                    g_game_state.shop.booster_items[i].type = ITEM_TYPE_SPECTRAL;
                    g_game_state.shop.booster_items[i].info.spectral.type = spectral_pick_type(excluded_spectrals, showman ? 0 : excluded_spectrals_count);
                    g_game_state.shop.booster_items[i].info.spectral.edition = CARD_EDITION_BASE;
                    g_game_state.shop.booster_items[i].info.spectral.sell_bonus = 0;
                    excluded_spectrals[excluded_spectrals_count++] = g_game_state.shop.booster_items[i].info.spectral.type;
                    continue;
                }
                g_game_state.shop.booster_items[i].type = ITEM_TYPE_TAROT;
                g_game_state.shop.booster_items[i].info.tarot.type =  game_util_get_new_tarot_type(excluded_tarots, excluded_tarots_count);
                g_game_state.shop.booster_items[i].info.tarot.edition = CARD_EDITION_BASE;
                g_game_state.shop.booster_items[i].info.tarot.sell_bonus = 0;

                excluded_tarots[excluded_tarots_count++] = g_game_state.shop.booster_items[i].info.tarot.type;
            }
            break;
        }
        case BOOSTER_PACK_TYPE_BUFFOON:
        {
            int excluded_joker_types[200];
            int excluded_joker_types_count = 0;
            for(int j = 0; j < g_game_state.jokers.joker_count; j++)
            {
                excluded_joker_types[excluded_joker_types_count++] = g_game_state.jokers.jokers[j].type;
            }

            g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 2;
            if (g_game_state.shop.opened_booster.size != BOOSTER_PACK_SIZE_NORMAL) g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 4;
            for(int i = 0; i < g_game_state.shop.booster_item_count; i++)
            {
                g_game_state.shop.booster_items[i].available = true;
                g_game_state.shop.booster_items[i].type = ITEM_TYPE_JOKER;
                g_game_state.shop.booster_items[i].info.joker.type = game_util_get_new_joker_type(excluded_joker_types, excluded_joker_types_count, false);
                g_game_state.shop.booster_items[i].info.joker.edition = game_util_get_shop_joker_edition();
                game_init_joker(&(g_game_state.shop.booster_items[i].info.joker));
                stake_roll_joker_stickers(&g_game_state, &(g_game_state.shop.booster_items[i].info.joker));

                excluded_joker_types[excluded_joker_types_count++] = g_game_state.shop.booster_items[i].info.joker.type;
            }
            break;
        }
        case BOOSTER_PACK_TYPE_CELESTIAL:
        {
            int excluded_planets[200];
            int excluded_planets_count = 0;

            g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 3;
            if (g_game_state.shop.opened_booster.size != BOOSTER_PACK_SIZE_NORMAL) g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 5;
            for(int i = 0; i < g_game_state.shop.booster_item_count; i++)
            {
                g_game_state.shop.booster_items[i].available = true;
                if (i == 0)
                {
                    int tele_planet = voucher_telescope_planet(&g_game_state);
                    if (tele_planet >= 0)
                    {
                        g_game_state.shop.booster_items[i].type = ITEM_TYPE_PLANET;
                        g_game_state.shop.booster_items[i].info.planet.type = tele_planet;
                        g_game_state.shop.booster_items[i].info.planet.edition = CARD_EDITION_BASE;
                        g_game_state.shop.booster_items[i].info.planet.sell_bonus = 0;
                        excluded_planets[excluded_planets_count++] = tele_planet;
                        continue;
                    }
                }
                if (game_init_booster_hidden_spectral(i, false, true)) continue;
                g_game_state.shop.booster_items[i].type = ITEM_TYPE_PLANET;
                g_game_state.shop.booster_items[i].info.planet.type = game_util_get_new_planet_type(excluded_planets, excluded_planets_count);
                g_game_state.shop.booster_items[i].info.planet.edition = CARD_EDITION_BASE;
                g_game_state.shop.booster_items[i].info.planet.sell_bonus = 0;

                excluded_planets[excluded_planets_count++] = g_game_state.shop.booster_items[i].info.planet.type;
            }
            break;
        }
        case BOOSTER_PACK_TYPE_SPECTRAL:
        {
            int excluded_spectrals[MAX_ITEM_TYPES];
            bool showman = joker_showman_allows_duplicates(g_game_state.jokers.jokers, g_game_state.jokers.joker_count);

            // Spectral pack: 2 cards (Jumbo/Mega: 4)
            g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 2;
            if (g_game_state.shop.opened_booster.size != BOOSTER_PACK_SIZE_NORMAL) g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 4;
            for(int i = 0; i < g_game_state.shop.booster_item_count; i++)
            {
                g_game_state.shop.booster_items[i].available = true;
                g_game_state.shop.booster_items[i].type = ITEM_TYPE_SPECTRAL;
                g_game_state.shop.booster_items[i].info.spectral.type = spectral_pick_pack_type(excluded_spectrals, showman ? 0 : i);
                g_game_state.shop.booster_items[i].info.spectral.edition = CARD_EDITION_BASE;
                g_game_state.shop.booster_items[i].info.spectral.sell_bonus = 0;

                excluded_spectrals[i] = g_game_state.shop.booster_items[i].info.spectral.type;
            }
            break;
        }
        case BOOSTER_PACK_TYPE_STANDARD:
        {
            g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 3;
            if (g_game_state.shop.opened_booster.size != BOOSTER_PACK_SIZE_NORMAL) g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 5;
            for(int i = 0; i < g_game_state.shop.booster_item_count; i++)
            {
                g_game_state.shop.booster_items[i].available = true;
                g_game_state.shop.booster_items[i].type = ITEM_TYPE_CARD;
                g_game_state.shop.booster_items[i].info.card.rank = rng_range(RNG_STREAM_BOOSTER, 0, 12);
                g_game_state.shop.booster_items[i].info.card.suit = rng_range(RNG_STREAM_BOOSTER, 0, 3);
                int enhancement, edition, seal;
                game_util_roll_standard_pack_card(&enhancement, &edition, &seal);
                g_game_state.shop.booster_items[i].info.card.edition = edition;
                g_game_state.shop.booster_items[i].info.card.enhancement = enhancement;
                g_game_state.shop.booster_items[i].info.card.extra_chips = 0;
                g_game_state.shop.booster_items[i].info.card.seal = seal;
                g_game_state.shop.booster_items[i].info.card.selected = false;
            }
            break;
        }
    }

    game_set_initial_final_shop_booster_item_position();

    g_game_state.highlighted_item = 0;
    g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
}

void game_set_initial_final_shop_item_position()
{
    for(int i = 0; i < g_game_state.shop.item_count; i++)
    {
        if (g_game_state.shop.items[i].available)
        {
            switch (g_game_state.shop.items[i].type)
            {
                case ITEM_TYPE_JOKER:
                {
                    g_game_state.shop.items[i].info.joker.draw.initial_x = g_game_state.shop.items[i].info.joker.draw.x;
                    g_game_state.shop.items[i].info.joker.draw.final_x = game_util_get_item_position(i, g_game_state.shop.item_count, DRAW_SHOP_SINGLE_X, DRAW_SHOP_SINGLE_WIDTH, CARD_WIDTH); // DRAW_SHOP_SINGLE_X - (CARD_WIDTH / 2.0f) + (i + 1) * DRAW_SHOP_SINGLE_WIDTH / ((float)g_game_state.shop.item_count + 1.0f);
                    g_game_state.shop.items[i].info.joker.draw.final_y = DRAW_SHOP_SINGLE_Y;
                    g_game_state.shop.items[i].info.joker.draw.initial_y = g_game_state.shop.items[i].info.joker.draw.y;
                    g_game_state.shop.items[i].info.joker.draw.angle = 0.0f;
                    g_game_state.shop.items[i].info.joker.draw.scale = 1.0f;
                    g_game_state.shop.items[i].info.joker.draw.white_factor = 0.0f;
                    g_game_state.shop.items[i].info.joker.draw.alpha = 1.0f;
                }
                    break;
                default:
                    break;
            }
        }
    }
}

void game_sell_consumable()
{
    audio_play_sfx(SFX_PAPER, 1.0f);
    automated_event_set(AUTOMATED_EVENT_SELL_CONSUMABLE, 0);
}

static bool game_use_consumable_item()
{
    if (g_game_state.consumables.items[g_game_state.highlighted_item].type == ITEM_TYPE_PLANET)
    {
        automated_event_set(AUTOMATED_EVENT_USE_PLANET, 0);
    }
    else if (g_game_state.consumables.items[g_game_state.highlighted_item].type == ITEM_TYPE_TAROT)
    {
        struct Tarot *tarot = &(g_game_state.consumables.items[g_game_state.highlighted_item].tarot);
        if (!game_util_can_tarot_be_used(tarot->type))
        {
            return false;
        }
        automated_event_set(AUTOMATED_EVENT_USE_TAROT, 0);
    }
    else if (g_game_state.consumables.items[g_game_state.highlighted_item].type == ITEM_TYPE_SPECTRAL)
    {
        if (!game_util_can_spectral_be_used(g_game_state.consumables.items[g_game_state.highlighted_item].spectral.type))
        {
            return false;
        }
        automated_event_set(AUTOMATED_EVENT_USE_TAROT, 0);
    }

    return true;
}

bool game_use_consumable()
{
    bool used = game_use_consumable_item();
    audio_play_sfx(used ? SFX_TAROT1 : SFX_CANCEL, 1.0f);
    return used;
}

static bool game_use_booster_pack_item()
{
    switch (g_game_state.shop.booster_items[g_game_state.highlighted_item].type)
    {
        case ITEM_TYPE_CARD:
        {
            automated_event_push(AUTOMATED_EVENT_ADD_BOOSTER_CARD, 0);
            break;
        }
        case ITEM_TYPE_JOKER:
        {
            if (g_game_state.shop.booster_items[g_game_state.highlighted_item].info.joker.edition != CARD_EDITION_NEGATIVE && !game_util_is_joker_slot_available()) return false;

            automated_event_set(AUTOMATED_EVENT_BUY_JOKER, 0);
            break;
        }
        case ITEM_TYPE_PLANET:
        {
            automated_event_set(AUTOMATED_EVENT_USE_PLANET, 0);
            break;
        }
        case ITEM_TYPE_TAROT:
        {
            struct Tarot *tarot = &(g_game_state.shop.booster_items[g_game_state.highlighted_item].info.tarot);
            if (!game_util_can_tarot_be_used(tarot->type))
            {
                return false;
            }
            automated_event_set(AUTOMATED_EVENT_USE_TAROT, 0);
            break;
        }
        case ITEM_TYPE_SPECTRAL:
        {
            if (!game_util_can_spectral_be_used(g_game_state.shop.booster_items[g_game_state.highlighted_item].info.spectral.type))
            {
                return false;
            }
            // spectrals share the tarot use event (it dispatches on the item type)
            automated_event_set(AUTOMATED_EVENT_USE_TAROT, 0);
            break;
        }
    }

    return true;
}

bool game_use_booster_item()
{
    bool used = game_use_booster_pack_item();
    audio_play_sfx(used ? SFX_TAROT1 : SFX_CANCEL, 1.0f);
    return used;
}

void game_sell_joker()
{
    if (g_game_state.highlighted_item < 0 || g_game_state.highlighted_item >= g_game_state.jokers.joker_count) return;
    if (!stake_joker_can_sell(&g_game_state.jokers.jokers[g_game_state.highlighted_item]) ||
        g_game_state.jokers.jokers[g_game_state.highlighted_item].pinned)
    {
        audio_play_sfx(SFX_CANCEL, 1.0f);
        return;
    }
    audio_play_sfx(SFX_PAPER, 1.0f);
    automated_event_set(AUTOMATED_EVENT_SELL_JOKER, 0);
}

void game_remove_joker(int index)
{
    if (g_game_state.jokers.jokers[index].edition == CARD_EDITION_NEGATIVE) g_game_state.jokers.negative_count--;
    for(int j = index+1; j < g_game_state.jokers.joker_count; j++)
    {
        g_game_state.jokers.jokers[j - 1] = g_game_state.jokers.jokers[j];
    }
    g_game_state.jokers.joker_count--;
}

void game_set_initial_final_joker_position()
{
    for(int i = 0; i < g_game_state.jokers.joker_count; i++)
    {
        g_game_state.jokers.jokers[i].draw.initial_x = g_game_state.jokers.jokers[i].draw.x;
        g_game_state.jokers.jokers[i].draw.final_x = game_util_get_item_position(i, g_game_state.jokers.joker_count, DRAW_JOKERS_X, DRAW_JOKERS_WIDTH, CARD_WIDTH); // DRAW_JOKERS_X - (CARD_WIDTH / 2.0f) + (i + 1) * DRAW_JOKERS_WIDTH / ((float)g_game_state.jokers.joker_count + 1.0f);
        g_game_state.jokers.jokers[i].draw.final_y = DRAW_JOKERS_Y;
        g_game_state.jokers.jokers[i].draw.initial_y = g_game_state.jokers.jokers[i].draw.y;
        g_game_state.jokers.jokers[i].draw.angle = 0.0f;
        g_game_state.jokers.jokers[i].draw.scale = 1.0f;
    }
}

void game_set_joker_position()
{
    for(int i = 0; i < g_game_state.jokers.joker_count; i++)
    {
        g_game_state.jokers.jokers[i].draw.initial_x = g_game_state.jokers.jokers[i].draw.final_x = g_game_state.jokers.jokers[i].draw.x = game_util_get_item_position(i, g_game_state.jokers.joker_count, DRAW_JOKERS_X, DRAW_JOKERS_WIDTH, CARD_WIDTH); //DRAW_JOKERS_X - (CARD_WIDTH / 2.0f) + (i + 1) * DRAW_JOKERS_WIDTH / ((float)g_game_state.jokers.joker_count + 1.0f);
        g_game_state.jokers.jokers[i].draw.initial_y = g_game_state.jokers.jokers[i].draw.final_y = g_game_state.jokers.jokers[i].draw.y = DRAW_JOKERS_Y;
        g_game_state.jokers.jokers[i].draw.angle = 0.0f;
        g_game_state.jokers.jokers[i].draw.scale = 1.0f;
    }
}

void game_set_initial_final_consumable_position()
{
    struct DrawObject *draw = NULL;
    for(int i = 0; i < g_game_state.consumables.item_count; i++)
    {
        draw = game_util_get_consumable_draw(&g_game_state.consumables.items[i]);
        draw->initial_x = draw->x;
        draw->final_x = game_util_get_item_position(i, g_game_state.consumables.item_count, DRAW_CONSUMABLES_X, DRAW_CONSUMABLES_WIDTH, CARD_WIDTH); //DRAW_CONSUMABLES_X - (CARD_WIDTH / 2.0f) + (i + 1) * DRAW_CONSUMABLES_WIDTH / ((float)g_game_state.consumables.item_count + 1.0f);
        draw->final_y = DRAW_JOKERS_Y;
        draw->initial_y = draw->y;
        draw->angle = 0.0f;
        draw->scale = 1.0f;
    }
}

void game_set_card_played_hand_final_position()
{
    for(int i = 0; i < g_game_state.played_hand.card_count; i++)
    {
        g_game_state.played_hand.cards[i]->draw.initial_x = g_game_state.played_hand.cards[i]->draw.x;
        g_game_state.played_hand.cards[i]->draw.initial_y = g_game_state.played_hand.cards[i]->draw.y;
        g_game_state.played_hand.cards[i]->draw.final_x = DRAW_HAND_X - (CARD_WIDTH / 2.0f) + (i + 1) * DRAW_HAND_WIDTH / ((float)g_game_state.played_hand.card_count + 1.0f);
        g_game_state.played_hand.cards[i]->draw.final_y = (g_game_state.played_hand.cards[i]->selected ? DRAW_SCORING_CARDS_Y : DRAW_PLAYED_CARDS_Y);
    }
}

void game_move_selected_cards_to_played_cards()
{
    audio_play_sfx(SFX_CARD_SLIDE1, 1.0f);
    struct Card *new_hand[MAX_CARDS];
    int count = 0;
    g_game_state.played_hand.card_count = 0;
    for(int i = 0; i < g_game_state.hand.card_count; i++)
    {
        if (g_game_state.hand.cards[i]->selected)
        {
            g_game_state.hand.cards[i]->selected = false;
            g_game_state.played_hand.cards[g_game_state.played_hand.card_count++] = g_game_state.hand.cards[i];
        }
        else
        {
            new_hand[count++] = g_game_state.hand.cards[i];
        }
    }

    g_game_state.selected_cards_count = 0;
    for(int i = 0; i < count; i++)
    {
        g_game_state.hand.cards[i] = new_hand[i];
    }
    g_game_state.hand.card_count = count;
}

void game_set_scoring_cards_in_played_hand()
{
    int scoring_cards[5];
    int scoring_card_count = 0;

    struct Card *cards[5];
    for(int i = 0; i < g_game_state.played_hand.card_count; i++)
    {
        cards[i] = g_game_state.played_hand.cards[i];
    }

    g_game_state.current_poker_hand = game_get_selected_poker_hand(cards, g_game_state.played_hand.card_count, scoring_cards, &scoring_card_count);
    if (game_util_has_joker_type(JOKER_TYPE_SPLASH))
    {
        for(int i = 0; i < g_game_state.played_hand.card_count; i++)
        {
            g_game_state.played_hand.cards[i]->selected = true;
        }
        g_game_state.scoring_card_count = g_game_state.played_hand.card_count;
    }
    else
    {
        for(int i = 0; i < scoring_card_count; i++)
        {
            g_game_state.played_hand.cards[scoring_cards[i]]->selected = true;
        }
        g_game_state.scoring_card_count = scoring_card_count;
    }
}

int game_cmp_sort_by_rank(const void *a, const void *b)
{
    int rank_a = (*(struct Card **)a)->enhancement == CARD_ENHANCEMENT_STONE ? -1 : (*(struct Card **)a)->rank;
    int rank_b = (*(struct Card **)b)->enhancement == CARD_ENHANCEMENT_STONE ? -1 : (*(struct Card **)b)->rank;
    int suit_a = (*(struct Card **)a)->enhancement == CARD_ENHANCEMENT_STONE ? -1 : (*(struct Card **)a)->suit;
    int suit_b = (*(struct Card **)b)->enhancement == CARD_ENHANCEMENT_STONE ? -1 : (*(struct Card **)b)->suit;
    int r_a = (int)(*(struct Card **)a)->draw.r;
    int r_b = (int)(*(struct Card **)b)->draw.r;
    return (rank_a == rank_b ? (suit_a == suit_b ? r_b - r_a : suit_b - suit_a) : rank_b - rank_a);
}

void game_sort_hand_by_rank()
{
    qsort(g_game_state.hand.cards, g_game_state.hand.card_count, sizeof(struct Card*), game_cmp_sort_by_rank);
}

int game_cmp_sort_by_suit(const void *a, const void *b)
{
    int suit_a = (*(struct Card **)a)->enhancement == CARD_ENHANCEMENT_STONE ? -1 : (*(struct Card **)a)->suit;
    int suit_b = (*(struct Card **)b)->enhancement == CARD_ENHANCEMENT_STONE ? -1 : (*(struct Card **)b)->suit;
    int rank_a = (*(struct Card **)a)->enhancement == CARD_ENHANCEMENT_STONE ? -1 : (*(struct Card **)a)->rank;
    int rank_b = (*(struct Card **)b)->enhancement == CARD_ENHANCEMENT_STONE ? -1 : (*(struct Card **)b)->rank;
    int r_a = (int)(*(struct Card **)a)->draw.r;
    int r_b = (int)(*(struct Card **)b)->draw.r;
    return suit_a == suit_b ? (rank_a == rank_b ? r_b - r_a : rank_b - rank_a) : suit_b - suit_a;
}

void game_sort_hand_by_suit()
{
    qsort(g_game_state.hand.cards, g_game_state.hand.card_count, sizeof(struct Card*), game_cmp_sort_by_suit);
}

void game_sort_hand()
{
    switch (g_game_state.sort_criteria)
    {
        case SORT_CRITERIA_RANK:
            game_sort_hand_by_rank();
            break;
        case SORT_CRITERIA_SUIT:
            game_sort_hand_by_suit();
            break;
    }
}

void game_start_ingame()
{
    g_game_state.stage = GAME_STAGE_INGAME;
    g_game_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
    game_util_copy_deck(&g_game_state.full_deck, &g_game_state.current_deck);
    game_util_shuffle_deck(&g_game_state.current_deck);
    g_game_state.hand.card_count = 0;
    g_game_state.played_hand.card_count = 0;
    g_game_state.highlighted_item = 0;
    g_game_state.selected_cards_count = 0;
    g_game_state.current_poker_hand = GAME_POKER_HAND_NONE;
    g_game_state.score = 0;
    g_game_state.current_base_chips = 0;
    g_game_state.current_base_mult = 0;
    g_game_state.show_highlighted_card = true;
    g_game_state.cash_out_value = 0;
    g_game_state.cash_out_blind = 0;
    g_game_state.cash_out_hands = 0;
    g_game_state.cash_out_discards = 0;
    g_game_state.cash_out_interest = 0;
    g_game_state.cash_out_jokers = 0;
    g_game_state.cash_out_tags = 0;
    g_game_state.cash_out_done = false;
    g_game_state.round++;

    tag_on_round_start(&g_game_state);

    g_game_state.hands_played_in_round = 0;
    g_game_state.discards_used_in_round = 0;
    g_game_state.first_hand_drawn = false;
    for (int i = 0; i < GAME_POKER_HAND_COUNT; i++)
    {
        g_game_state.poker_hands_played_this_round[i] = 0;
    }

    event_clear_popups();
    g_game_state.cash_out_panel_y = SCREEN_HEIGHT;

    g_game_state.moving_card = false;
    g_game_state.reorder_zone = 0;
    g_game_state.reorder_origin = -1;

    g_game_state.current_hands = game_util_get_hands();
    g_game_state.current_discards = game_util_get_discards();

    bool smeared = game_util_has_joker_type(JOKER_TYPE_SMEARED_JOKER);
    bool pareidolia = game_util_has_joker_type(JOKER_TYPE_PAREIDOLIA);
    blind_on_start(&g_game_state, smeared, pareidolia);
    if (blind_current_is_boss(&g_game_state)) audio_play_sfx(SFX_GONG, 1.0f);

    game_set_joker_position();

    // Chicot disables the Boss Blind immediately when the round starts
    if (game_util_get_real_joker_type_count(JOKER_TYPE_CHICOT) > 0 &&
        joker_chicot_should_disable_boss(blind_current_is_boss(&g_game_state), g_game_state.blind_state.disabled))
    {
        blind_disable(&g_game_state, smeared, pareidolia);
        for (int i = 0; i < g_game_state.jokers.joker_count; i++)
        {
            if (game_util_get_real_joker_type(i) == JOKER_TYPE_CHICOT &&
                !g_game_state.jokers.jokers[i].debuffed)
            {
                event_add_pop_joker(i, 30);
                event_add_show_text_joker(i, SCORE_NUMBER_TEXT_FILTER, "Boss Disabled!", 30);
            }
        }
    }

    game_set_hand_y(DRAW_HAND_Y);

    int initial_draw = MIN(game_util_get_hand_size(), (int)g_game_state.current_deck.card_count);
    automated_event_push(AUTOMATED_EVENT_DRAW, 1, initial_draw);
}

void game_init_full_deck()
{
    if (challenge_active() != NULL) challenge_build_full_deck(challenge_active(), &g_game_state);
    else deck_build_full_deck(&g_game_state);
    for (int i = 0; i < g_game_state.all_cards.card_count; i++)
    {
        game_init_draw_object(&(g_game_state.all_cards.cards[i].draw));
    }
}

void game_start_shop(bool init);

bool game_init_load_file_values()
{
    char buffer[128];

    game_draw_loading_text("Loading \"settings.ini\"", COLOR_WHITE, COLOR_BLACK);
    if (!ini_open("settings.ini"))
    {
        game_draw_loading_text("Could not open \"settings.ini\"", COLOR_TEXT_YELLOW, COLOR_BLACK);
        return true;
    }

    enum IniTokenType token_type;
    do
    {
        token_type = ini_read_token(buffer, 128);
        if (token_type == INI_TOKEN_KEY)
        {
            if (!strcmp(buffer, "archive_file_name"))
            {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE) return false;
                strcpy(g_settings.archive_file_name, buffer);
            }
            else if (!strcmp(buffer, "seed"))
            {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE) return false;
                strncpy(g_settings.seed, buffer, sizeof(g_settings.seed) - 1);
                g_settings.seed[sizeof(g_settings.seed) - 1] = '\0';
            }
            else if (!strcmp(buffer, "hand_size"))
            {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE) return false;
                int value = atoi(buffer);
                g_settings.hand_size = CLAMP(value, 1, 100);
            }
            else if (!strcmp(buffer, "hands"))
            {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE) return false;
                int value = atoi(buffer);
                g_settings.hands = CLAMP(value, 1, 100);
            }
            else if (!strcmp(buffer, "discards"))
            {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE) return false;
                int value = atoi(buffer);
                g_settings.discards = CLAMP(value, 1, 100);
            }
            else if (!strcmp(buffer, "wealth"))
            {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE) return false;
                int value = atoi(buffer);
                g_settings.wealth = CLAMP(value, 0, 10000);
            }
            else if (!strcmp(buffer, "joker_slots"))
            {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE) return false;
                int value = atoi(buffer);
                g_settings.joker_slots = CLAMP(value, 0, 100);
            }
            else if (!strcmp(buffer, "consumable_slots"))
            {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE) return false;
                int value = atoi(buffer);
                g_settings.consumable_slots = CLAMP(value, 0, MAX_CONSUMABLES - 1);
            }
            else if (!strcmp(buffer, "shop_item_slots"))
            {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE) return false;
                int value = atoi(buffer);
                g_settings.shop_item_slots = CLAMP(value, 0, MAX_ITEM_TYPES - 1);
            }
            else if (!strcmp(buffer, "shop_booster_slots"))
            {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE) return false;
                int value = atoi(buffer);
                g_settings.shop_booster_slots = CLAMP(value, 0, MAX_ITEM_TYPES - 1);
            }
            else if (!strcmp(buffer, "audio"))
            {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE) return false;
                g_settings.audio = !strcmp(buffer, "true") || !strcmp(buffer, "1");
            }
            else if (!strcmp(buffer, "move_cards"))
            {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE) return false;
                g_settings.move_cards = !(!strcmp(buffer, "false") || !strcmp(buffer, "0"));
            }
            else if (!strcmp(buffer, "overclock"))
            {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE) return false;
                g_settings.overclock = (!strcmp(buffer, "true") || !strcmp(buffer, "1"));
            }
            else if (!strcmp(buffer, "high_contrast"))
            {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE) return false;
                g_settings.high_contrast = (!strcmp(buffer, "true") || !strcmp(buffer, "1"));
            }
            else if (!strcmp(buffer, "unlock_all"))
            {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE) return false;
                g_settings.unlock_all = !(!strcmp(buffer, "false") || !strcmp(buffer, "0"));
            }
            else if (!strcmp(buffer, "ante_score_scaling"))
            {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE) return false;
                int value = atoi(buffer);
                g_settings.ante_score_scaling = CLAMP(value, 1, 3);
            }
            else if (!strcmp(buffer, "speed"))
            {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE) return false;
                int value = atoi(buffer);
                g_settings.speed = CLAMP(value, 1, 5);
            }
            else if (!strcmp(buffer, "deck"))
            {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE) return false;
                int value = atoi(buffer);
                g_settings.deck = CLAMP(value, 0, DECK_TYPE_COUNT - 1);
            }
            else if (!strcmp(buffer, "stake"))
            {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE) return false;
                int value = atoi(buffer);
                g_settings.stake = CLAMP(value, 0, STAKE_COUNT - 1);
            }
        }
        else if (token_type == INI_TOKEN_ERROR)
        {
            game_draw_loading_text("Error reading \"settings.ini\"", COLOR_TEXT_RED, COLOR_BLACK);
            return false;
        }
    } while (token_type != INI_TOKEN_EOF);

    ini_close();

    return true;
}

void game_set_random_blinds()
{
    g_game_state.current_blinds[0] = g_blind_types[GAME_BLIND_SMALL];
    g_game_state.current_blinds[1] = g_blind_types[GAME_BLIND_LARGE];

    int boss_type = blind_pick_boss(g_game_state.blind_state.boss_used, g_game_state.ante, g_blind_types);
    g_game_state.current_blinds[2] = g_blind_types[boss_type];
}

static int s_pending_challenge = -1;   // set by game_new_challenge_run, consumed by the next game_init_logic

void game_init_logic()
{
    // A new run can start while events are still queued (pause menu, game over)
    automated_event_clear();
    event_init();
    g_freeze_cards = false;
    game_set_hand_y(DRAW_HAND_Y);
    g_run_info_tab = 0;

    // Deterministic run seeding (settings.ini `seed`; vanilla-style pools)
    g_game_state.challenge = s_pending_challenge;
    s_pending_challenge = -1;
    challenge_activate(g_game_state.challenge);
    g_game_state.inflation = 0;
    shop_set_inflation(0);
    if (challenge_set_seed(challenge_active()) != NULL) rng_set_seed(challenge_set_seed(challenge_active()));
    else rng_set_seed(g_settings.seed);

    g_booster_packs_weights_total = 0.0;    // recomputed per run; accumulating skewed every later run's pack rolls
    for (int i = 0; i < BOOSTER_PACK_TYPE_COUNT; i++)
    {
        for (int j = 0; j < BOOSTER_PACK_SIZE_COUNT; j++)
        {
            g_booster_packs_weights_total += g_booster_packs_weights[i][j];
        }
    }

    // Cavendish's .enabled is vanilla's gros_michel_extinct pool flag
    g_joker_types[JOKER_TYPE_CAVENDISH].enabled = false;

    g_game_state.score = 0.0;
    g_game_state.ante = 1;
    g_game_state.blind = GAME_BLIND_SMALL;
    g_game_state.selected_deck = CLAMP(g_settings.deck, 0, DECK_TYPE_COUNT - 1);
    g_game_state.selected_stake = CLAMP(g_settings.stake, 0, STAKE_COUNT - 1);
    if (g_game_state.challenge >= 0)    // vanilla challenges: White Stake, the plain deck (bonuses skipped in deck_apply_to_run)
    {
        g_game_state.selected_deck = DECK_RED;
        g_game_state.selected_stake = 0;
    }
    g_game_state.endless = false;
    g_game_state.total_hands = g_settings.hands;
    g_game_state.total_discards = g_settings.discards;
    g_game_state.round = 0;
    g_game_state.wealth = g_settings.wealth;
    g_game_state.base_hand_size = g_settings.hand_size;
    g_game_state.run_hand_size_modifier = 0;
    g_game_state.ectoplasm_uses = 0;
    g_game_state.double_tags = 0;
    g_game_state.first_hand_drawn = false;
    memset(&g_game_state.blind_state, 0, sizeof(g_game_state.blind_state));
    g_game_state.blind_state.chip_target_mult = 1.0;
    for (int i = 0; i < GAME_POKER_HAND_COUNT; i++)
    {
        g_game_state.poker_hands_played_this_round[i] = 0;
    }
    g_game_state.joker_slots = g_settings.joker_slots;
    g_game_state.consumable_slots = g_settings.consumable_slots;

    g_game_state.last_used_consumable_item_type = -1;
    g_game_state.last_used_consumable_tarot_planet_type = -1;

    g_game_state.stage = g_game_state.previous_stage = GAME_STAGE_BLINDS;
    g_game_state.sub_stage = g_game_state.previous_sub_stage = GAME_SUBSTAGE_BLINDS_DEFAULT;
    g_game_state.input_focused_zone = g_game_state.previous_input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
    g_game_state.highlighted_item = 0;
    g_game_state.selected_cards_count = 0;
    g_game_state.played_hand.card_count = 0;
    g_game_state.moving_card = false;
    g_game_state.reorder_zone = 0;
    g_game_state.reorder_origin = -1;
    g_game_state.cross_pressed = false;
    event_clear_popups();
    g_game_state.cash_out_panel_y = SCREEN_HEIGHT;

    g_game_state.sort_criteria = SORT_CRITERIA_RANK;

    g_game_state.flush_five_enabled = false;
    g_game_state.flush_house_enabled = false;
    g_game_state.five_of_a_kind_enabled = false;

    g_game_state.ante_score_scaling = g_settings.ante_score_scaling - 1;

    g_game_state.hand.card_count = 0;

    g_game_state.poker_hand_base_chips[GAME_POKER_HAND_NONE] = 0;
    g_game_state.poker_hand_base_mult[GAME_POKER_HAND_NONE] = 0;
    g_game_state.poker_hand_level[GAME_POKER_HAND_NONE] = 1;
    g_game_state.poker_hand_base_chips[GAME_POKER_HAND_HIGH_CARD] = 5;
    g_game_state.poker_hand_base_mult[GAME_POKER_HAND_HIGH_CARD] = 1;
    g_game_state.poker_hand_level[GAME_POKER_HAND_HIGH_CARD] = 1;
    g_game_state.poker_hand_base_chips[GAME_POKER_HAND_PAIR] = 10;
    g_game_state.poker_hand_base_mult[GAME_POKER_HAND_PAIR] = 2;
    g_game_state.poker_hand_level[GAME_POKER_HAND_PAIR] = 1;
    g_game_state.poker_hand_base_chips[GAME_POKER_HAND_TWO_PAIR] = 20;
    g_game_state.poker_hand_base_mult[GAME_POKER_HAND_TWO_PAIR] = 2;
    g_game_state.poker_hand_level[GAME_POKER_HAND_TWO_PAIR] = 1;
    g_game_state.poker_hand_base_chips[GAME_POKER_HAND_THREE_OF_A_KIND] = 30;
    g_game_state.poker_hand_base_mult[GAME_POKER_HAND_THREE_OF_A_KIND] = 3;
    g_game_state.poker_hand_level[GAME_POKER_HAND_THREE_OF_A_KIND] = 1;
    g_game_state.poker_hand_base_chips[GAME_POKER_HAND_STRAIGHT] = 30;
    g_game_state.poker_hand_base_mult[GAME_POKER_HAND_STRAIGHT] = 4;
    g_game_state.poker_hand_level[GAME_POKER_HAND_STRAIGHT] = 1;
    g_game_state.poker_hand_base_chips[GAME_POKER_HAND_FLUSH] = 35;
    g_game_state.poker_hand_base_mult[GAME_POKER_HAND_FLUSH] = 4;
    g_game_state.poker_hand_level[GAME_POKER_HAND_FLUSH] = 1;
    g_game_state.poker_hand_base_chips[GAME_POKER_HAND_FULL_HOUSE] = 40;
    g_game_state.poker_hand_base_mult[GAME_POKER_HAND_FULL_HOUSE] = 4;
    g_game_state.poker_hand_level[GAME_POKER_HAND_FULL_HOUSE] = 1;
    g_game_state.poker_hand_base_chips[GAME_POKER_HAND_FOUR_OF_A_KIND] = 60;
    g_game_state.poker_hand_base_mult[GAME_POKER_HAND_FOUR_OF_A_KIND] = 7;
    g_game_state.poker_hand_level[GAME_POKER_HAND_FOUR_OF_A_KIND] = 1;
    g_game_state.poker_hand_base_chips[GAME_POKER_HAND_STRAIGHT_FLUSH] = 100;
    g_game_state.poker_hand_base_mult[GAME_POKER_HAND_STRAIGHT_FLUSH] = 8;
    g_game_state.poker_hand_level[GAME_POKER_HAND_STRAIGHT_FLUSH] = 1;
    g_game_state.poker_hand_base_chips[GAME_POKER_HAND_FIVE_OF_A_KIND] = 120;
    g_game_state.poker_hand_base_mult[GAME_POKER_HAND_FIVE_OF_A_KIND] = 12;
    g_game_state.poker_hand_level[GAME_POKER_HAND_FIVE_OF_A_KIND] = 1;
    g_game_state.poker_hand_base_chips[GAME_POKER_HAND_FLUSH_HOUSE] = 140;
    g_game_state.poker_hand_base_mult[GAME_POKER_HAND_FLUSH_HOUSE] = 14;
    g_game_state.poker_hand_level[GAME_POKER_HAND_FLUSH_HOUSE] = 1;
    g_game_state.poker_hand_base_chips[GAME_POKER_HAND_FLUSH_FIVE] = 160;
    g_game_state.poker_hand_base_mult[GAME_POKER_HAND_FLUSH_FIVE] = 16;
    g_game_state.poker_hand_level[GAME_POKER_HAND_FLUSH_FIVE] = 1;

    game_init_full_deck();
    game_util_copy_deck(&g_game_state.full_deck, &g_game_state.current_deck);

    g_game_state.jokers.joker_count = 0;
    g_game_state.jokers.negative_count = 0;
    g_game_state.consumables.item_count = 0;

    game_set_joker_position();

    // Shop stuff
    g_game_state.shop.total_items = g_settings.shop_item_slots;
    g_game_state.shop.total_boosters = g_settings.shop_booster_slots;
    g_game_state.shop.reroll_cost = 5;
    g_game_state.in_tag_pack = false;
    g_game_state.cash_out_tags = 0;
    g_game_state.cash_out_discards = 0;
    voucher_init_run(&g_game_state);
    tag_init_run(&g_game_state);
    deck_apply_to_run(&g_game_state);
    stake_apply_to_run(&g_game_state);
    if (challenge_active() != NULL)
    {
        const struct ChallengeDef *ch = challenge_active();
        for (int i = 0; i < ch->joker_count; i++)
        {
            struct Joker j;
            memset(&j, 0, sizeof(j));
            j.type = ch->jokers[i].type;
            j.edition = ch->jokers[i].edition;
            j.eternal = ch->jokers[i].eternal;
            j.pinned = ch->jokers[i].pinned;
            game_add_joker(&j);
        }
        for (int i = 0; i < g_game_state.jokers.joker_count; i++) game_init_draw_object(&g_game_state.jokers.jokers[i].draw);
        game_set_joker_position();
        for (int i = 0; i < g_game_state.jokers.joker_count; i++)
        {
            struct DrawObject *d = &g_game_state.jokers.jokers[i].draw;
            d->initial_x = d->x = d->final_x;
            d->initial_y = d->y = d->final_y;
        }
    }
    for (int i = 0; i < g_game_state.consumables.item_count; i++)
    {
        game_init_draw_object(game_util_get_consumable_draw(&g_game_state.consumables.items[i]));
    }
    game_set_initial_final_consumable_position();
    // Starting consumables (Ghost Deck's Hex) must start in their slot, not slide in from (0,0).
    for (int i = 0; i < g_game_state.consumables.item_count; i++)
    {
        struct DrawObject *draw = game_util_get_consumable_draw(&g_game_state.consumables.items[i]);
        draw->initial_x = draw->x = draw->final_x;
        draw->initial_y = draw->y = draw->final_y;
    }

    game_set_random_blinds();

    // Initialize stats
    g_game_state.stats.cards_played = 0;
    g_game_state.stats.cards_discarded = 0;
    g_game_state.stats.cards_purchased = 0;
    g_game_state.stats.max_score = 0.0;
    g_game_state.stats.times_rerolled = 0;
    g_game_state.stats.hands_played_total = 0;
    g_game_state.stats.unused_discards_total = 0;
    g_game_state.stats.most_played_poker_hand = GAME_POKER_HAND_NONE;
    for(int i = 0; i < GAME_POKER_HAND_COUNT; i++)
    {
        g_game_state.stats.poker_hands_played[i] = 0;
    }

    g_game_state.deck_info.partial = false;
    g_game_state.deck_info.effective = false;
}

// ---- run lifecycle: new run, checkpoints, continue ----

static struct Profile g_profile;

// True between starting / continuing a run and its end; HOME quit and suspend never write a save outside a run.
static bool g_run_active = false;

struct Profile *game_get_profile()
{
    return &g_profile;
}

void game_load_profile()
{
    save_utility_load_profile(&g_profile);
}

int game_get_profile_slot()
{
    return save_utility_get_slot();
}

// Title screen only. The run left in RAM by Pause > Main Menu was already checkpointed to the old slot;
// it must not be snapshotted into the new one (HOME / sleep), so it stops being "active" here.
bool game_switch_profile(int slot)
{
    if (!save_utility_set_slot(slot)) return false;
    g_run_active = false;
    game_load_profile();
    return true;
}

static void game_record_run_end(bool won)
{
    if (won || !g_game_state.endless)
    {
        profile_record_run(&g_profile, won, g_game_state.ante, g_game_state.selected_stake);
    }
    else
    {
        profile_note_ante(&g_profile, g_game_state.ante);   // an Endless run was already counted as a win
    }
    save_utility_save_profile(&g_profile);
}

// Cavendish's g_joker_types[].enabled (gros_michel_extinct) lives outside GameState; bit 0 mirrors it in the save
static void game_pack_joker_pool_flags()
{
    g_game_state.joker_pool_flags = g_joker_types[JOKER_TYPE_CAVENDISH].enabled ? 1 : 0;
}

static void game_unpack_joker_pool_flags()
{
    g_joker_types[JOKER_TYPE_CAVENDISH].enabled = (g_game_state.joker_pool_flags & 1) != 0;
}

// Stage-start checkpoint: Continue re-runs the stage set-up (same RNG state, same result).
bool game_save_checkpoint()
{
    game_pack_joker_pool_flags();
    g_game_state.snapshot_live = false;
    return save_utility_save_run(&g_game_state, &g_profile);
}

// Live snapshot at a stable point (flow_snapshot): the hand / shop stock is stored, Continue resumes in place.
static bool game_save_live_snapshot()
{
    game_pack_joker_pool_flags();
    g_game_state.snapshot_live = true;
    bool ok = save_utility_save_run(&g_game_state, &g_profile);
    g_game_state.snapshot_live = false;
    return ok;
}


void game_set_run_active(bool active) { g_run_active = active; }   // tests start runs without game_new_run

void game_delete_save()
{
    g_run_active = false;
    save_utility_delete_run(&g_profile);
}

bool game_has_save()
{
    return save_utility_has_run();
}

void game_new_challenge_run(int challenge, const char *seed)
{
    s_pending_challenge = (challenge >= 0 && challenge < CHALLENGE_COUNT) ? challenge : -1;
    game_new_run(0, 0, seed);
}

void game_new_run(int deck, int stake, const char *seed)
{
    g_settings.deck = CLAMP(deck, 0, DECK_TYPE_COUNT - 1);
    g_settings.stake = CLAMP(stake, 0, STAKE_COUNT - 1);
    strncpy(g_settings.seed, seed, sizeof(g_settings.seed) - 1);
    g_settings.seed[sizeof(g_settings.seed) - 1] = '\0';

    game_init_logic();
    game_save_checkpoint();
    g_run_active = true;
}

// Live snapshot: put the restored hand / shop on screen without touching the (already restored) RNG.
static void game_resume_live()
{
    g_game_state.previous_stage = g_game_state.stage;
    g_game_state.previous_sub_stage = g_game_state.sub_stage;
    g_game_state.highlighted_item = 0;
    if (g_game_state.stage == GAME_STAGE_SHOP)
    {
        game_start_shop(false);
        for (int i = 0; i < g_game_state.shop.total_vouchers; i++) game_init_draw_object(&g_game_state.shop.vouchers[i].draw);
        game_set_shop_item_position();
        game_set_shop_booster_position();
        return;
    }
    g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
    g_game_state.show_highlighted_card = true;
    g_game_state.cash_out_value = g_game_state.cash_out_blind = g_game_state.cash_out_hands = 0;
    g_game_state.cash_out_discards = g_game_state.cash_out_interest = g_game_state.cash_out_jokers = g_game_state.cash_out_tags = 0;
    g_game_state.cash_out_done = false;
    g_game_state.cash_out_panel_y = SCREEN_HEIGHT;
    game_set_hand_y(DRAW_HAND_Y);
    game_set_card_hand_final_positions();
    for (int i = 0; i < g_game_state.hand.card_count; i++)
    {
        struct DrawObject *draw = &g_game_state.hand.cards[i]->draw;
        draw->x = draw->initial_x = draw->final_x;
        draw->y = draw->initial_y = draw->final_y;
    }
}

bool game_continue_run()
{
    game_init_logic();      // resets everything the save file does not carry
    save_clear_last_result();
    if (!save_utility_load_run(&g_game_state))
    {
        // A file from an unknown (newer) format is kept; only data of a known format that fails is dropped.
        bool keep_file = save_last_result() == SAVE_RESULT_UNKNOWN_VERSION;
        game_init_logic();
        if (!keep_file) game_delete_save();
        return false;
    }

    g_run_active = true;
    challenge_activate(g_game_state.challenge);
    shop_set_inflation(g_game_state.inflation);

    // game_init_draw_object below draws the seeded RNG; the stage set-up must start from the saved state
    uint64_t saved_rng[RNG_STREAM_COUNT];
    rng_get_state(saved_rng);

    strncpy(g_settings.seed, rng_get_seed(), sizeof(g_settings.seed) - 1);
    g_settings.deck = g_game_state.selected_deck;
    g_settings.stake = g_game_state.selected_stake;
    game_unpack_joker_pool_flags();

    for (int i = 0; i < g_game_state.all_cards.card_count; i++)
    {
        game_init_draw_object(&g_game_state.all_cards.cards[i].draw);
    }
    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
    {
        game_init_draw_object(&g_game_state.jokers.jokers[i].draw);
    }
    game_set_joker_position();
    for (int i = 0; i < g_game_state.consumables.item_count; i++)
    {
        game_init_draw_object(game_util_get_consumable_draw(&g_game_state.consumables.items[i]));
    }
    game_set_initial_final_consumable_position();
    for (int i = 0; i < g_game_state.consumables.item_count; i++)
    {
        struct DrawObject *draw = game_util_get_consumable_draw(&g_game_state.consumables.items[i]);
        draw->x = draw->final_x;
        draw->y = draw->final_y;
    }

    g_game_state.current_blinds[0] = g_blind_types[GAME_BLIND_SMALL];
    g_game_state.current_blinds[1] = g_blind_types[GAME_BLIND_LARGE];
    g_game_state.current_blinds[2] = g_blind_types[g_game_state.current_blinds[2].type];

    if (g_game_state.snapshot_live)
    {
        g_game_state.snapshot_live = false;
        game_resume_live();
        rng_set_state(saved_rng);
        return true;
    }
    rng_set_state(saved_rng);

    // The save was taken just before the stage set-up ran; run it again (same RNG state, same result).
    int stage = g_game_state.stage;
    int sub_stage = g_game_state.sub_stage;
    g_game_state.stage = g_game_state.previous_stage = GAME_STAGE_BLINDS;
    g_game_state.sub_stage = g_game_state.previous_sub_stage = GAME_SUBSTAGE_BLINDS_DEFAULT;
    g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
    if (stage == GAME_STAGE_SHOP && sub_stage == GAME_SUBSTAGE_SHOP_MAIN)
    {
        g_game_state.stage = GAME_STAGE_SHOP;
        game_start_shop(true);
    }
    else if (stage == GAME_STAGE_INGAME && sub_stage == GAME_SUBSTAGE_INGAME_PICK_HAND)
    {
        game_start_ingame();
    }
    return true;
}

extern int g_automated_event_stack_pos;

// Pause -> Main Menu, HOME quit, suspend: snapshot at a stable point, otherwise the last checkpoint stands.
// Returns FLOW_SNAP_NOW when written, FLOW_SNAP_WAIT when an event is still running (retry), else FLOW_SNAP_NO.
int game_autosave_on_exit()
{
    if (!g_run_active) return FLOW_SNAP_NO;   // title screen or finished run: keep whatever is on disk
    bool busy = flow_busy(g_automated_event_stack_pos, 0 /* entity events are animation only; g_event_count never decrements */, g_game_state.played_hand.card_count);
    enum FlowSnapshot snap = flow_snapshot(g_game_state.stage, g_game_state.sub_stage, busy);
    if (snap != FLOW_SNAP_NOW) return snap;
    bool ok = flow_snapshot_is_live(g_game_state.stage) ? game_save_live_snapshot() : game_save_checkpoint();
    return ok ? FLOW_SNAP_NOW : FLOW_SNAP_NO;
}

static void game_update_music()
{
    int track = flow_music_track(g_game_state.stage, g_game_state.sub_stage, g_game_state.shop.opened_booster.type,
                                 g_game_state.stage == GAME_STAGE_INGAME && blind_current_is_boss(&g_game_state));
    if (track != FLOW_TRACK_KEEP) audio_set_music_stage((enum MusicStage)track);
}

void game_increment_played_poker_hand(int poker_hand)
{
    g_game_state.stats.poker_hands_played[poker_hand]++;
    g_game_state.poker_hands_played_this_round[poker_hand]++;
    if (g_game_state.stats.poker_hands_played[poker_hand] > g_game_state.stats.poker_hands_played[g_game_state.stats.most_played_poker_hand])
    {
        g_game_state.stats.most_played_poker_hand = poker_hand;
    }
}

void game_level_up_poker_hand(int poker_hand)
{
    int planet_type = game_util_get_planet_type_of_poker_hand(poker_hand);
    if (planet_type < 0) return;

    g_game_state.poker_hand_base_chips[poker_hand] += g_planet_types[planet_type].chips;
    g_game_state.poker_hand_base_mult[poker_hand] += g_planet_types[planet_type].mult;
    g_game_state.poker_hand_level[poker_hand]++;
}

void game_go_to_next_blind()
{
    // Perkeo: at end of shop, create a Negative copy of 1 random consumable
    // (Blueprint/Brainstorm compatible)
    if (g_game_state.previous_stage == GAME_STAGE_SHOP)
    {
        bool created = false;
        for (int i = 0; i < g_game_state.jokers.joker_count; i++)
        {
            if (game_util_get_joker_type(i) == JOKER_TYPE_PARKEO)
            {
                if (joker_perkeo_duplicate_consumable(&g_game_state.consumables))
                {
                    struct ConsumableItem *item = &g_game_state.consumables.items[g_game_state.consumables.item_count - 1];
                    struct DrawObject *draw = game_util_get_consumable_draw(item);
                    game_init_draw_object(draw);
                    game_set_object_off_screen(draw);
                    event_add_pop_joker(i, 30);
                    event_add_show_text_joker(i, SCORE_NUMBER_TEXT_FILTER, "Duplicated!", 30);
                    created = true;
                }
            }
        }
        if (created)
        {
            event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
        }
    }

    g_game_state.shop_d6_active = false;
    g_game_state.stage = GAME_STAGE_BLINDS;
    g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
    g_game_state.blind++;
    if (g_game_state.blind > GAME_BLIND_LARGE+1)
    {
        g_game_state.blind = GAME_BLIND_SMALL;
        g_game_state.ante++;
        blind_on_new_ante(&g_game_state);
        voucher_on_new_ante(&g_game_state);
        tag_roll_ante_blind_tags(&g_game_state);
        game_set_random_blinds();
    }

    game_save_checkpoint();
}

static void game_shop_populate_single_slot(int i, int excluded_joker_types[], int *excluded_joker_types_count,
                                           int excluded_tarots[], int *excluded_tarots_count,
                                           int excluded_planets[], int *excluded_planets_count,
                                           int excluded_spectrals[], int *excluded_spectrals_count)
{
    g_game_state.shop.items[i].available = true;
    g_game_state.shop.items[i].free_override = false;

    int forced_rarity = tag_consume_store_joker_create(&g_game_state);
    enum ItemType item_type = (forced_rarity >= 0) ? ITEM_TYPE_JOKER : voucher_roll_shop_item_type(&g_game_state, deck_spectral_rate(&g_game_state));
    switch (item_type)
    {
        case ITEM_TYPE_JOKER:
        {
            g_game_state.shop.items[i].type = ITEM_TYPE_JOKER;
            if (forced_rarity >= 0)
            {
                g_game_state.shop.items[i].info.joker.type = game_util_get_new_joker_type_of_rarity(excluded_joker_types, *excluded_joker_types_count, forced_rarity);
                g_game_state.shop.items[i].free_override = true;
            }
            else
            {
                g_game_state.shop.items[i].info.joker.type = game_util_get_new_joker_type(excluded_joker_types, *excluded_joker_types_count, false);
            }
            game_init_joker(&g_game_state.shop.items[i].info.joker);
            stake_roll_joker_stickers(&g_game_state, &g_game_state.shop.items[i].info.joker);
            g_game_state.shop.items[i].info.joker.edition = game_util_get_shop_joker_edition();
            tag_consume_store_joker_modify(&g_game_state, &g_game_state.shop.items[i].info.joker, &g_game_state.shop.items[i].free_override);
            excluded_joker_types[(*excluded_joker_types_count)++] = g_game_state.shop.items[i].info.joker.type;
            break;
        }
        case ITEM_TYPE_TAROT:
        {
            g_game_state.shop.items[i].type = ITEM_TYPE_TAROT;
            g_game_state.shop.items[i].info.tarot.type = game_util_get_new_tarot_type(excluded_tarots, *excluded_tarots_count);
            g_game_state.shop.items[i].info.tarot.edition = CARD_EDITION_BASE;
            g_game_state.shop.items[i].info.tarot.sell_bonus = 0;
            excluded_tarots[(*excluded_tarots_count)++] = g_game_state.shop.items[i].info.tarot.type;
            break;
        }
        case ITEM_TYPE_PLANET:
        {
            g_game_state.shop.items[i].type = ITEM_TYPE_PLANET;
            g_game_state.shop.items[i].info.planet.type = game_util_get_new_planet_type(excluded_planets, *excluded_planets_count);
            g_game_state.shop.items[i].info.planet.edition = CARD_EDITION_BASE;
            g_game_state.shop.items[i].info.planet.sell_bonus = 0;
            excluded_planets[(*excluded_planets_count)++] = g_game_state.shop.items[i].info.planet.type;
            break;
        }
        case ITEM_TYPE_CARD:
        {
            struct Card *c = &g_game_state.shop.items[i].info.card;
            memset(c, 0, sizeof(*c));
            g_game_state.shop.items[i].type = ITEM_TYPE_CARD;
            c->rank = (uint8_t)rng_range(RNG_STREAM_OTHER, 0, CARD_RANK_COUNT - 1);
            c->suit = (uint8_t)rng_range(RNG_STREAM_OTHER, 0, 3);
            c->enhancement = CARD_ENHANCEMENT_NONE;
            c->edition = CARD_EDITION_BASE;
            c->seal = CARD_SEAL_NONE;
            voucher_illusion_roll_card(&g_game_state, c);
            break;
        }
        case ITEM_TYPE_SPECTRAL:
        {
            bool showman = joker_showman_allows_duplicates(g_game_state.jokers.jokers, g_game_state.jokers.joker_count);
            g_game_state.shop.items[i].type = ITEM_TYPE_SPECTRAL;
            g_game_state.shop.items[i].info.spectral.type = spectral_pick_type(excluded_spectrals, showman ? 0 : *excluded_spectrals_count);
            g_game_state.shop.items[i].info.spectral.edition = CARD_EDITION_BASE;
            g_game_state.shop.items[i].info.spectral.sell_bonus = 0;
            excluded_spectrals[(*excluded_spectrals_count)++] = g_game_state.shop.items[i].info.spectral.type;
            break;
        }
    }
}

void game_shop_set_singles()
{
    int excluded_joker_types[200];
    int excluded_joker_types_count = 0;
    for(int j = 0; j < g_game_state.jokers.joker_count; j++)
    {
        excluded_joker_types[excluded_joker_types_count++] = g_game_state.jokers.jokers[j].type;
    }

    int excluded_tarots[200];
    int excluded_tarots_count = 0;
    int excluded_planets[200];
    int excluded_planets_count = 0;
    int excluded_spectrals[200];
    int excluded_spectrals_count = 0;
    for(int j = 0; j < g_game_state.consumables.item_count; j++)
    {
        if (g_game_state.consumables.items[j].type == ITEM_TYPE_TAROT)
        {
            excluded_tarots[excluded_tarots_count++] = g_game_state.consumables.items[j].tarot.type;
        }
        else if (g_game_state.consumables.items[j].type == ITEM_TYPE_PLANET)
        {
            excluded_planets[excluded_planets_count++] = g_game_state.consumables.items[j].planet.type;
        }
        else if (g_game_state.consumables.items[j].type == ITEM_TYPE_SPECTRAL)
        {
            excluded_spectrals[excluded_spectrals_count++] = g_game_state.consumables.items[j].spectral.type;
        }
    }

    g_game_state.shop.item_count = g_game_state.shop.total_items;
    for (int i = 0; i < g_game_state.shop.total_items; i++)
    {
        game_shop_populate_single_slot(i, excluded_joker_types, &excluded_joker_types_count,
                                       excluded_tarots, &excluded_tarots_count,
                                       excluded_planets, &excluded_planets_count,
                                       excluded_spectrals, &excluded_spectrals_count);
    }
    game_set_shop_item_position();
}

void game_shop_set_boosters()
{
    g_game_state.shop.booster_count = g_game_state.shop.total_boosters;
    for (int i = 0; i < g_game_state.shop.total_boosters; i++)
    {
        g_game_state.shop.boosters[i].available = true;
        g_game_state.shop.boosters[i].free_override = false;
        if (i == 0 && g_game_state.round == 1 && g_game_state.ante == 1)
        {
            g_game_state.shop.boosters[i].booster.type = BOOSTER_PACK_TYPE_BUFFOON;
            g_game_state.shop.boosters[i].booster.size = BOOSTER_PACK_SIZE_NORMAL;
        }
        else
        {
            game_util_get_new_booster_pack(&(g_game_state.shop.boosters[i].booster.type), &(g_game_state.shop.boosters[i].booster.size));
        }
        g_game_state.shop.boosters[i].booster.image = random_int(0, BOOSTER_PACK_MAX_IMAGES - 1);
    }

    game_set_shop_booster_position();
}

void game_start_shop(bool init)
{
    g_game_state.score = 0.0;
    g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;

    if (init)
    {
        g_game_state.shop.rerolls = 0;

        voucher_shop_enter(&g_game_state);
        tag_on_shop_start(&g_game_state);
        for (int i = 0; i < g_game_state.shop.total_vouchers; i++)
        {
            game_init_draw_object(&g_game_state.shop.vouchers[i].draw);
        }

        game_shop_set_singles();
        game_shop_set_boosters();
        tag_on_shop_final_pass(&g_game_state);
    }
}

void game_shop_reroll()
{
    if (!game_util_can_buy(game_util_get_reroll_cost()))
    {
        audio_play_sfx(SFX_CANCEL, 1.0f);
        return;
    }
    audio_play_sfx(SFX_COIN2, 1.0f);

    g_game_state.wealth -= game_util_get_reroll_cost();

    g_game_state.shop.rerolls++;

    // Flash Card: +2 Mult per reroll in the shop (not Blueprint-copied)
    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
    {
        if (game_util_get_real_joker_type(i) == JOKER_TYPE_FLASH_CARD)
        {
            joker_flash_card_on_reroll(&g_game_state.jokers.jokers[i]);
            event_add_pop_joker(i, 20);
            char msg[24];
            snprintf(msg, sizeof(msg), "+%d Mult", g_game_state.jokers.jokers[i].param1);
            event_add_show_text_joker(i, SCORE_NUMBER_TEXT_RED, msg, 25);
        }
    }

    game_shop_set_singles();

    g_game_state.stats.times_rerolled++;
}

void game_remove_card_from_played_hand(int index)
{
    if (g_game_state.played_hand.cards[index]->selected)
    {
        g_game_state.scoring_card_count--;
    }

    for (int i = index + 1; i < g_game_state.played_hand.card_count; i++)
    {
        g_game_state.played_hand.cards[i - 1] = g_game_state.played_hand.cards[i];
    }
    g_game_state.played_hand.card_count--;
}

void game_remove_card_from_full_deck(struct Card *card)
{
    static int glass_variant = 0;   // cosmetic alternation; must not touch the seeded RNG
    if (card != NULL)
    {
        if (card->enhancement == CARD_ENHANCEMENT_GLASS) audio_play_sfx(glass_variant++ & 1 ? SFX_GLASS2 : SFX_GLASS1, 1.0f);
        else audio_play_sfx(SFX_SLICE, 1.0f);
    }

    bool found = false;
    for (int i = 0; i < g_game_state.full_deck.card_count; i++)
    {
        if (card == g_game_state.full_deck.cards[i])
        {
            found = true;
        }

        if (found && i < g_game_state.full_deck.card_count - 1)
        {
            g_game_state.full_deck.cards[i] = g_game_state.full_deck.cards[i+1];
        }
    }

    if (found)
    {
        g_game_state.full_deck.card_count--;
        game_notify_card_destroyed(card);
    }
}

void game_notify_card_destroyed(struct Card *card)
{
    int faces = game_util_is_card_face(card) ? 1 : 0;
    int glass = card->enhancement == CARD_ENHANCEMENT_GLASS ? 1 : 0;
    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
    {
        struct Joker *j = &g_game_state.jokers.jokers[i];
        if (joker_on_cards_destroyed(j, faces, glass))
        {
            event_add_pop_joker(i, 30);
            char msg[24];
            snprintf(msg, sizeof(msg), "X%g Mult", (double)j->param1 / 100.0);
            event_add_show_text_joker(i, SCORE_NUMBER_TEXT_RED, msg, 30);
        }
    }
}

void game_notify_cards_added(int count)
{
    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
    {
        struct Joker *j = &g_game_state.jokers.jokers[i];
        if (joker_on_playing_cards_added(j, count))
        {
            event_add_pop_joker(i, 30);
            char msg[24];
            snprintf(msg, sizeof(msg), "X%g Mult", (double)j->param1 / 100.0);
            event_add_show_text_joker(i, SCORE_NUMBER_TEXT_RED, msg, 30);
        }
    }
}

void game_init_draw_object(struct DrawObject *draw)
{
    draw->alpha = 1.0f;
    draw->angle = 0.0f;
    draw->scale = 1.0f;
    draw->white_factor = 0.0f;
    draw->r = random_float(0.0f, 1000.0f);
}

struct Card *game_set_new_card()
{
    if (g_game_state.all_cards.card_count >= MAX_CARDS) return NULL;

    g_game_state.all_cards.card_count++;
    return &g_game_state.all_cards.cards[g_game_state.all_cards.card_count-1];
}

void game_add_card_to_full_deck(struct Card *card)
{
    g_game_state.full_deck.cards[g_game_state.full_deck.card_count] = card;
    g_game_state.full_deck.card_count++;
    game_notify_cards_added(1);
}

void game_add_card_to_hand(struct Card *card)
{
    g_game_state.hand.cards[g_game_state.hand.card_count] = card;
    g_game_state.hand.card_count++;
}

void game_add_card_shuffled_to_current_deck(struct Card *card)
{
    g_game_state.current_deck.card_count++;
    int card_position = rng_range(RNG_STREAM_OTHER, 0, g_game_state.current_deck.card_count - 1);

    if (card_position < g_game_state.current_deck.card_count - 1)
    {
        for (int i = g_game_state.current_deck.card_count - 1; i > card_position; i--)
        {
            g_game_state.current_deck.cards[i] = g_game_state.current_deck.cards[i - 1];
        }
    }
    g_game_state.current_deck.cards[card_position] = card;
}

void game_init_tarot(struct Tarot *tarot, int type, int edition)
{
    tarot->type = type;
    tarot->edition = edition;
    tarot->sell_bonus = 0;
    game_init_draw_object(&(tarot->draw));
}

void game_init_planet(struct Planet *planet, int type, int edition)
{
    planet->type = type;
    planet->edition = edition;
    planet->sell_bonus = 0;
    game_init_draw_object(&(planet->draw));
}

void game_add_random_tarot_consumable()
{
    if (!game_util_has_room_in_consumables()) return;

    int excluded[MAX_CONSUMABLES];
    int excluded_count = 0;
    for (int i = 0; i < g_game_state.consumables.item_count; i++)
    {
        if (g_game_state.consumables.items[i].type == ITEM_TYPE_TAROT)
        {
            excluded[excluded_count++] = g_game_state.consumables.items[i].tarot.type;
        }
    }

    int tarot_type = game_util_get_new_tarot_type(excluded, excluded_count);
    struct ConsumableItem *item = &(g_game_state.consumables.items[g_game_state.consumables.item_count++]);
    item->type = ITEM_TYPE_TAROT;
    game_init_tarot(&(item->tarot), tarot_type, CARD_EDITION_BASE);
    game_set_object_off_screen(&(item->tarot.draw));
    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
}

// Seance / Sixth Sense: create_card('Spectral', G.consumeables) skips spectrals already held
void game_add_random_spectral_consumable()
{
    if (!game_util_has_room_in_consumables()) return;

    int excluded[MAX_CONSUMABLES];
    int excluded_count = 0;
    if (!joker_showman_allows_duplicates(g_game_state.jokers.jokers, g_game_state.jokers.joker_count))
    {
        for (int i = 0; i < g_game_state.consumables.item_count; i++)
        {
            if (g_game_state.consumables.items[i].type == ITEM_TYPE_SPECTRAL) excluded[excluded_count++] = g_game_state.consumables.items[i].spectral.type;
        }
    }

    struct ConsumableItem *item = &(g_game_state.consumables.items[g_game_state.consumables.item_count++]);
    item->type = ITEM_TYPE_SPECTRAL;
    item->spectral.type = spectral_pick_type(excluded, excluded_count);
    item->spectral.edition = CARD_EDITION_BASE;
    item->spectral.sell_bonus = 0;
    game_init_draw_object(&(item->spectral.draw));
    game_set_object_off_screen(&(item->spectral.draw));
    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
}

static void game_on_joker_added(int type)
{
    if (g_game_state.stage != GAME_STAGE_INGAME) return;

    bool smeared = game_util_has_joker_type(JOKER_TYPE_SMEARED_JOKER);
    bool pareidolia = game_util_has_joker_type(JOKER_TYPE_PAREIDOLIA);

    // Chicot added mid-boss (e.g. via The Soul) immediately disables the Boss Blind
    if (type == JOKER_TYPE_CHICOT &&
        joker_chicot_should_disable_boss(blind_current_is_boss(&g_game_state), g_game_state.blind_state.disabled))
    {
        bool was_manacle = g_game_state.blind_state.manacle_active;
        blind_disable(&g_game_state, smeared, pareidolia);
        int chicot_idx = g_game_state.jokers.joker_count - 1;
        if (chicot_idx >= 0)
        {
            event_add_pop_joker(chicot_idx, 30);
            event_add_show_text_joker(chicot_idx, SCORE_NUMBER_TEXT_FILTER, "Boss Disabled!", 30);
        }
        if (was_manacle && g_game_state.current_deck.card_count > 0)
        {
            game_draw_card_into_hand();
            game_sort_hand();
            event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, 0, 0, 0, 10);
        }
    }
    else if (type == JOKER_TYPE_SMEARED_JOKER || type == JOKER_TYPE_PAREIDOLIA)
    {
        blind_refresh_all_debuffs(&g_game_state, smeared, pareidolia);
    }
}

// Joker created by a consumable (Judgement/Wraith/The Soul): create_card polls an edition
void game_add_new_joker(int type)
{
    struct Joker *joker = &(g_game_state.jokers.jokers[g_game_state.jokers.joker_count]);
    joker->type = type;
    joker->edition = game_util_get_shop_joker_edition();
    joker->sell_bonus = 0;
    stake_clear_joker_stickers(joker);
    game_init_joker(joker);
    game_set_object_off_screen(&(joker->draw));
    g_game_state.jokers.joker_count++;
    if (joker->edition == CARD_EDITION_NEGATIVE)
    {
        g_game_state.jokers.negative_count++;
        audio_play_sfx(SFX_NEGATIVE, 1.0f);
    }
    game_on_joker_added(type);
}

void game_add_joker(struct Joker *joker)
{
    g_game_state.jokers.jokers[g_game_state.jokers.joker_count] = *joker;
    game_init_joker(&(g_game_state.jokers.jokers[g_game_state.jokers.joker_count]));
    g_game_state.jokers.joker_count++;
    if (joker->edition == CARD_EDITION_NEGATIVE)
    {
        g_game_state.jokers.negative_count++;
        audio_play_sfx(SFX_NEGATIVE, 1.0f);
    }
    game_on_joker_added(joker->type);
}

void game_set_object_off_screen(struct DrawObject *draw)
{
    draw->initial_x = draw->x = (SCREEN_WIDTH - CARD_WIDTH) / 2.0f;
    draw->initial_y = draw->y = -CARD_HEIGHT;
}

void game_go_back_to_previous_stage()
{
    g_game_state.stage = g_game_state.previous_stage;
    g_game_state.sub_stage = g_game_state.previous_sub_stage;
    g_game_state.input_focused_zone = g_game_state.previous_input_focused_zone;
}

void game_go_to_stage(int stage, int sub_stage)
{
    g_game_state.previous_stage = g_game_state.stage;
    g_game_state.previous_sub_stage = g_game_state.sub_stage;
    g_game_state.previous_input_focused_zone = g_game_state.input_focused_zone;
    g_game_state.stage = stage;
    g_game_state.sub_stage = sub_stage;

    if (sub_stage == GAME_SUBSTAGE_DECK_INFO && g_game_state.previous_sub_stage != sub_stage)
    {
        game_draw_offscreen_deck_info();
        g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK_INFO_CLOSE;
        g_game_state.deck_info.current_card_x = -1;
        g_game_state.deck_info.current_card_y = -1;
    }

    if (sub_stage == GAME_SUBSTAGE_RUN_INFO)
    {
        g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_RUN_INFO_CLOSE;
    }

    switch(stage)
    {
        case GAME_STAGE_INGAME:
        {
            switch(sub_stage)
            {
                case GAME_SUBSTAGE_INGAME_PICK_HAND:
                {
                    game_save_checkpoint();     // start of round: Continue deals the same hand again
                    game_start_ingame();
                    break;
                }
                case GAME_SUBSTAGE_INGAME_WON:
                {
                    audio_play_sfx(SFX_WIN, 1.0f);
                    g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_CASH_OUT_PANEL;
                    break;
                }
                case GAME_SUBSTAGE_INGAME_WON_END:
                {
                    audio_play_sfx(SFX_WIN, 1.0f);
                    game_record_run_end(true);
                    game_delete_save();
                    g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_YOU_WIN_PANEL;
                    break;
                }
                case GAME_SUBSTAGE_INGAME_LOST_END:
                {
                    game_record_run_end(false);
                    game_delete_save();
                    g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_GAME_OVER_PANEL;
                    break;
                }
            }
            break;
        }
        case GAME_STAGE_BLINDS:
        {
            if (g_game_state.previous_stage != GAME_STAGE_BLINDS)
            {
                game_go_to_next_blind();
            }
            break;
        }
        case GAME_STAGE_SHOP:
        {
            switch (sub_stage)
            {
                case GAME_SUBSTAGE_SHOP_MAIN:
                {
                    bool init = g_game_state.previous_stage != GAME_STAGE_SHOP;
                    if (init) game_save_checkpoint();   // before the stock is rolled: Continue rolls the same shop
                    game_start_shop(init);
                    break;
                }
                case GAME_SUBSTAGE_SHOP_BOOSTER_HAND:
                case GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND:
                {
                    game_init_booster_items();
                    break;
                }
            }
            break;
        }
    }
}

extern int g_automated_event_stack_pos;

bool game_is_busy(void)
{
    return g_automated_event_stack_pos >= 0;
}

static int reorder_zone_count(int location)
{
    switch (location)
    {
        case EVENT_CARD_LOCATION_JOKER:       return g_game_state.jokers.joker_count;
        case EVENT_CARD_LOCATION_CONSUMABLES: return g_game_state.consumables.item_count;
        case EVENT_CARD_LOCATION_HAND:        return g_game_state.hand.card_count;
        default:                              return 0;
    }
}

static void reorder_swap_elements(int location, int a, int b)
{
    switch (location)
    {
        case EVENT_CARD_LOCATION_JOKER:
        {
            struct Joker tmp = g_game_state.jokers.jokers[a];
            g_game_state.jokers.jokers[a] = g_game_state.jokers.jokers[b];
            g_game_state.jokers.jokers[b] = tmp;
            break;
        }
        case EVENT_CARD_LOCATION_CONSUMABLES:
        {
            struct ConsumableItem tmp = g_game_state.consumables.items[a];
            g_game_state.consumables.items[a] = g_game_state.consumables.items[b];
            g_game_state.consumables.items[b] = tmp;
            break;
        }
        case EVENT_CARD_LOCATION_HAND:
        {
            struct Card *tmp = g_game_state.hand.cards[a];
            g_game_state.hand.cards[a] = g_game_state.hand.cards[b];
            g_game_state.hand.cards[b] = tmp;
            break;
        }
        default:
            break;
    }
}

static void reorder_refresh_positions(int location)
{
    switch (location)
    {
        case EVENT_CARD_LOCATION_JOKER:
            game_set_joker_position();
            break;
        case EVENT_CARD_LOCATION_CONSUMABLES:
        {
            for (int i = 0; i < g_game_state.consumables.item_count; i++)
            {
                struct DrawObject *draw = game_util_get_consumable_draw(&g_game_state.consumables.items[i]);
                if (draw != NULL)
                {
                    float x = game_util_get_item_position(i, g_game_state.consumables.item_count,
                                                          DRAW_CONSUMABLES_X, DRAW_CONSUMABLES_WIDTH, CARD_WIDTH);
                    draw->initial_x = draw->final_x = draw->x = x;
                    draw->initial_y = draw->final_y = draw->y = DRAW_JOKERS_Y;
                    draw->angle = 0.0f;
                    draw->scale = 1.0f;
                }
            }
            break;
        }
        case EVENT_CARD_LOCATION_HAND:
            game_set_card_hand_positions();
            break;
        default:
            break;
    }
}

bool game_reorder_begin(int location, int index)
{
    if (game_is_busy() || g_game_state.moving_card) return false;
    int count = reorder_zone_count(location);
    if (count <= 0 || index < 0 || index >= count) return false;
    if (location == EVENT_CARD_LOCATION_JOKER && g_game_state.jokers.jokers[index].pinned) return false;

    g_game_state.moving_card = true;
    g_game_state.reorder_zone = location;
    g_game_state.reorder_origin = index;
    g_game_state.highlighted_item = index;
    audio_play_sfx(SFX_CARD_SELECT, 1.0f);
    return true;
}

bool game_reorder_step(int delta)
{
    if (!g_game_state.moving_card || game_is_busy()) return false;
    if (delta != -1 && delta != 1) return false;

    int location = g_game_state.reorder_zone;
    int count = reorder_zone_count(location);
    int src = g_game_state.highlighted_item;
    int dst = src + delta;
    if (src < 0 || src >= count || dst < 0 || dst >= count) return false;
    if (location == EVENT_CARD_LOCATION_JOKER && g_game_state.jokers.jokers[dst].pinned) return false;   // pinned stays leftmost

    reorder_swap_elements(location, src, dst);
    g_game_state.highlighted_item = dst;
    reorder_refresh_positions(location);
    audio_play_sfx(SFX_CARD_SLIDE1, 1.0f);
    return true;
}

bool game_reorder_confirm(void)
{
    if (!g_game_state.moving_card) return false;
    int location = g_game_state.reorder_zone;
    g_game_state.moving_card = false;
    g_game_state.reorder_zone = 0;
    g_game_state.reorder_origin = -1;
    reorder_refresh_positions(location);
    audio_play_sfx(SFX_CARD_DESELECT, 1.0f);
    return true;
}

bool game_reorder_cancel(void)
{
    if (!g_game_state.moving_card) return false;
    int location = g_game_state.reorder_zone;
    int count = reorder_zone_count(location);
    int cur = g_game_state.highlighted_item;
    int orig = g_game_state.reorder_origin;

    if (cur >= 0 && cur < count && orig >= 0 && orig < count)
    {
        while (cur > orig)
        {
            reorder_swap_elements(location, cur, cur - 1);
            cur--;
        }
        while (cur < orig)
        {
            reorder_swap_elements(location, cur, cur + 1);
            cur++;
        }
        g_game_state.highlighted_item = orig;
    }

    g_game_state.moving_card = false;
    g_game_state.reorder_zone = 0;
    g_game_state.reorder_origin = -1;
    reorder_refresh_positions(location);
    audio_play_sfx(SFX_CANCEL, 1.0f);
    return true;
}

uint32_t g_game_counter = 0;

void game_update()
{
    if (input_was_button_pressed(INPUT_BUTTON_START))
    {
        menu_open_pause();
        return;
    }

    bool no_input = automated_event_run();
    event_run();

    game_input_update(no_input);

    if (!no_input) g_freeze_cards = false;

    game_update_music();

    g_game_counter++;
}

