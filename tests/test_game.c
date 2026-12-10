// tests/test_game.c — the REAL scoring state machine (src/automated_events.c with game.c / game_util.c)
// driven on the host: a scripted run state is played through automated_event_score() and the
// resulting score / money are compared with numbers worked out by hand from vanilla's rules.
// Platform hooks come from tests/host_stubs.c; expected values are in each row's comment.

#include "tests.h"
#include <stdlib.h>
#include "global.h"

void automated_event_set(int event_id, int num_params, ...);
bool automated_event_run();
void automated_event_clear();
extern int g_automated_event_stack_pos;

struct JokerSpec { int type; int param; int edition; int param2; };
// stored +1 so that zero-filled array slots mean "no joker"; -1 leaves a counter at game_init_joker's value
#define J(t)            { (t) + 1, -1, CARD_EDITION_BASE, -1 }
#define JP(t, p)        { (t) + 1, p, CARD_EDITION_BASE, -1 }
#define JE(t, e)        { (t) + 1, -1, e, -1 }
#define JP2(t, p, q)    { (t) + 1, p, CARD_EDITION_BASE, q }

#define MAX_SPEC_JOKERS 6

struct Scenario
{
    const char *name;
    struct JokerSpec jokers[MAX_SPEC_JOKERS];
    const char *played;     // "AS KS 7H/glass": rank (2-9 T J Q K A), suit (H C D S), /modifiers
    const char *held;       // cards left in hand
    double chips, mult;     // expected final chips and mult (score = chips * mult)
    int money;              // expected money change from scoring
    int dollars;            // starting money (0 -> 4)
    int discards;           // discards left (0 -> 3, -1 -> none)
    int hands_played;       // hands already played this round
    int hands_left;         // hands left AFTER this one (0 -> 3, -1 -> none: the final hand)
    const char *deck;       // extra cards that only sit in the full deck
    double mult_hi;         // when > 0 the mult may be anywhere in [mult, mult_hi] (random jokers)
    int deck_type;          // DECK_* (0 -> Red)
    int prior_hand, prior_played;   // poker hand already played this many times before this hand
};

static int rank_of(char c)
{
    static const char *R = "23456789TJQKA";
    const char *p = strchr(R, c);
    return p ? (int)(p - R) : -1;
}

static int suit_of(char c)
{
    switch (c) { case 'H': return CARD_SUIT_HEARTS; case 'C': return CARD_SUIT_CLUBS; case 'D': return CARD_SUIT_DIAMONDS; default: return CARD_SUIT_SPADES; }
}

static void apply_modifier(struct Card *card, const char *m)
{
    if (!strcmp(m, "bonus")) card->enhancement = CARD_ENHANCEMENT_BONUS;
    else if (!strcmp(m, "mult")) card->enhancement = CARD_ENHANCEMENT_MULT;
    else if (!strcmp(m, "wild")) card->enhancement = CARD_ENHANCEMENT_WILD;
    else if (!strcmp(m, "glass")) card->enhancement = CARD_ENHANCEMENT_GLASS;
    else if (!strcmp(m, "steel")) card->enhancement = CARD_ENHANCEMENT_STEEL;
    else if (!strcmp(m, "stone")) card->enhancement = CARD_ENHANCEMENT_STONE;
    else if (!strcmp(m, "gold")) card->enhancement = CARD_ENHANCEMENT_GOLD;
    else if (!strcmp(m, "lucky")) card->enhancement = CARD_ENHANCEMENT_LUCKY;
    else if (!strcmp(m, "foil")) card->edition = CARD_EDITION_FOIL;
    else if (!strcmp(m, "holo")) card->edition = CARD_EDITION_HOLOGRAPHIC;
    else if (!strcmp(m, "poly")) card->edition = CARD_EDITION_POLYCHROME;
    else if (!strcmp(m, "goldseal")) card->seal = CARD_SEAL_GOLD;
    else if (!strcmp(m, "redseal")) card->seal = CARD_SEAL_RED;
    else if (!strcmp(m, "blueseal")) card->seal = CARD_SEAL_BLUE;
    else if (!strcmp(m, "purpleseal")) card->seal = CARD_SEAL_PURPLE;
    else TEST_ASSERT(!"unknown card modifier");
}

// "AS KH/foil" -> cards appended to the hand (selected when `played`); each is also added to the full deck
static int add_cards(const char *spec, bool played)
{
    int added = 0;
    char buf[512];
    strncpy(buf, spec, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    for (char *tok = strtok(buf, " "); tok; tok = strtok(NULL, " "))
    {
        struct Card *card = game_set_new_card();
        memset(card, 0, sizeof(*card));
        card->rank = (uint8_t)rank_of(tok[0]);
        card->suit = (uint8_t)suit_of(tok[1]);
        card->selected = played;
        for (char *m = strchr(tok, '/'); m; m = strchr(m + 1, '/'))
        {
            char name[16];
            size_t n = strcspn(m + 1, "/");
            memcpy(name, m + 1, n);
            name[n] = '\0';
            apply_modifier(card, name);
        }
        game_add_card_to_full_deck(card);
        game_add_card_to_hand(card);
        added++;
    }
    return added;
}

// a new run in the playing state with an empty hand and empty full deck
static void fresh_run(int deck_type)
{
    g_settings.seed[0] = 'T'; g_settings.seed[1] = 'E'; g_settings.seed[2] = 'S'; g_settings.seed[3] = 'T'; g_settings.seed[4] = '\0';
    g_settings.deck = deck_type;
    game_init_logic();
    game_start_ingame();
    automated_event_clear();            // drop the opening deal; the hand is scripted below
    g_game_state.hand.card_count = 0;
    g_game_state.full_deck.card_count = 0;
}

// play the scripted hand through the real score event until the score is added; returns the score gained
static double play(const struct Scenario *s, int *money_gain)
{
    fresh_run(s->deck_type);

    g_game_state.stats.poker_hands_played[s->prior_hand] = s->prior_played;

    int played = add_cards(s->played, true);
    if (s->held) add_cards(s->held, false);
    if (s->deck)
    {
        int extra = add_cards(s->deck, false);
        g_game_state.hand.card_count -= extra;      // deck-only cards are not dealt
    }
    for (int i = 0; i < MAX_SPEC_JOKERS && s->jokers[i].type > 0; i++)
    {
        struct Joker j;
        memset(&j, 0, sizeof(j));
        j.type = (uint8_t)(s->jokers[i].type - 1);
        j.edition = (uint8_t)s->jokers[i].edition;
        game_add_joker(&j);
        if (s->jokers[i].param >= 0) g_game_state.jokers.jokers[g_game_state.jokers.joker_count - 1].param1 = s->jokers[i].param;
        if (s->jokers[i].param2 >= 0) g_game_state.jokers.jokers[g_game_state.jokers.joker_count - 1].param2 = s->jokers[i].param2;
    }
    g_game_state.selected_cards_count = played;
    g_game_state.wealth = s->dollars ? s->dollars : 4;
    g_game_state.current_discards = s->discards ? MAX(s->discards, 0) : 3;
    g_game_state.hands_played_in_round = s->hands_played;
    g_game_state.current_hands = s->hands_left ? MAX(s->hands_left, 0) : 3;
    g_game_state.score = 0;

    int wealth_before = g_game_state.wealth;
    automated_event_set(AUTOMATED_EVENT_SCORE, 0);
    for (int step = 0; step < 400000 && g_game_state.score == 0.0 && g_automated_event_stack_pos >= 0; step++)
    {
        automated_event_run();
    }
    *money_gain = g_game_state.wealth - wealth_before;
    return g_game_state.score;
}

#define NOJ { { 0 } }

// extra deck-only cards for the Erosion rows
#define TWOS_10 "2H 2H 2H 2H 2H 2H 2H 2H 2H 2H"
#define TWOS_38 TWOS_10 " " TWOS_10 " " TWOS_10 " 2H 2H 2H 2H 2H 2H 2H 2H"
#define TWOS_48 TWOS_38 " " TWOS_10
#define TWOS_50 TWOS_48 " 2H 2H"
#define TWOS_51 TWOS_50 " 2H"

static const struct Scenario SCENARIOS[] = {
    // ---- the 13 poker hands at level 1 (base chips + card chips) x base mult ----
    { "High Card: ace",              NOJ, "AS",             "", 5 + 11, 1 },
    { "Pair of 7s",                  NOJ, "7S 7H",          "", 10 + 14, 2 },
    { "Two Pair",                    NOJ, "7S 7H 5D 5C",    "", 20 + 24, 2 },
    { "Three of a Kind",             NOJ, "7S 7H 7D",       "", 30 + 21, 3 },
    { "Straight",                    NOJ, "5S 6H 7D 8C 9S", "", 30 + 35, 4 },
    { "Straight, ace low",           NOJ, "AS 2H 3D 4C 5S", "", 30 + 25, 4 },
    { "Straight, ace high",          NOJ, "TS JH QD KC AS", "", 30 + 51, 4 },
    { "Flush",                       NOJ, "2S 5S 7S 9S KS", "", 35 + 33, 4 },
    { "Full House",                  NOJ, "7S 7H 7D 5C 5H", "", 40 + 31, 4 },
    { "Four of a Kind",              NOJ, "7S 7H 7D 7C",    "", 60 + 28, 7 },
    { "Straight Flush",              NOJ, "5S 6S 7S 8S 9S", "", 100 + 35, 8 },
    { "Five of a Kind",              NOJ, "7S 7H 7D 7C 7S", "", 120 + 35, 12 },
    { "Flush House",                 NOJ, "7S 7S 7S 5S 5S", "", 140 + 31, 14 },
    { "Flush Five",                  NOJ, "7S 7S 7S 7S 7S", "", 160 + 35, 16 },

    // ---- card enhancements, editions and seals ----
    { "Bonus card +30 chips",        NOJ, "AS/bonus",       "", 5 + 11 + 30, 1 },
    { "Mult card +4 mult",           NOJ, "AS/mult",        "", 16, 1 + 4 },
    { "Glass card x2 mult",          NOJ, "AS/glass",       "", 16, 2 },
    { "Stone card +50 chips",        NOJ, "AS KS/stone",    "", 5 + 11 + 50, 1 },
    { "Wild card scores as any suit",NOJ, "2S 5S 7S 9S KH/wild", "", 35 + 33, 4 },
    { "Steel card held x1.5",        NOJ, "AS",             "KH/steel", 16, 1.5 },
    { "Two steel cards held x2.25",  NOJ, "AS",             "KH/steel QH/steel", 16, 2.25 },
    { "Gold card held (no score)",   NOJ, "AS",             "KH/gold", 16, 1 },
    { "Foil +50 chips",              NOJ, "AS/foil",        "", 16 + 50, 1 },
    { "Holographic +10 mult",        NOJ, "AS/holo",        "", 16, 11 },
    { "Polychrome x1.5 mult",        NOJ, "AS/poly",        "", 16, 1.5 },
    { "Gold seal pays $3",           NOJ, "AS/goldseal",    "", 16, 1, .money = 3 },
    { "Red seal retriggers",         NOJ, "AS/redseal",     "", 5 + 11 + 11, 1 },
    { "Red seal + bonus retriggers both", NOJ, "AS/redseal/bonus", "", 5 + 2 * (11 + 30), 1 },
    { "Debuff-free ace scores only once", NOJ, "AS",        "", 16, 1 },

    // ---- jokers: flat and conditional (+mult / +chips / xmult) ----
    { "Joker +4 mult",               { J(JOKER_TYPE_JOKER) },         "7S 7H", "", 24, 2 + 4 },
    { "Greedy Joker +3 per diamond", { J(JOKER_TYPE_GREEDY_JOKER) },  "7D 7H", "", 24, 2 + 3 },
    { "Lusty Joker +3 per heart",    { J(JOKER_TYPE_LUSTY_JOKER) },   "7D 7H", "", 24, 2 + 3 },
    { "Wrathful Joker +3 per spade", { J(JOKER_TYPE_WRATHFUL_JOKER) },"7S 7H", "", 24, 2 + 3 },
    { "Gluttonous Joker +3 per club",{ J(JOKER_TYPE_GLUTTONOUS_JOKER) },"7C 7H", "", 24, 2 + 3 },
    { "Greedy Joker: both diamonds", { J(JOKER_TYPE_GREEDY_JOKER) },  "7D 7D", "", 24, 2 + 6 },
    { "Greedy Joker: no diamond",    { J(JOKER_TYPE_GREEDY_JOKER) },  "7S 7H", "", 24, 2 },
    { "Jolly Joker +8 on a pair",    { J(JOKER_TYPE_JOLLY_JOKER) },   "7S 7H", "", 24, 2 + 8 },
    { "Jolly Joker: no pair",        { J(JOKER_TYPE_JOLLY_JOKER) },   "AS", "", 16, 1 },
    { "Jolly Joker: pair inside trips", { J(JOKER_TYPE_JOLLY_JOKER) },"7S 7H 7D", "", 51, 3 + 8 },
    { "Zany Joker +12 on trips",     { J(JOKER_TYPE_ZANY_JOKER) },    "7S 7H 7D", "", 51, 3 + 12 },
    { "Mad Joker +10 on two pair", { J(JOKER_TYPE_MAD_JOKER) }, "7S 7H 5D 5C", "", 44, 2 + 10 },
    { "Crazy Joker +12 on straight", { J(JOKER_TYPE_CRAZY_JOKER) },   "5S 6H 7D 8C 9S", "", 65, 4 + 12 },
    { "Droll Joker +10 on flush",    { J(JOKER_TYPE_DROLL_JOKER) },   "2S 5S 7S 9S KS", "", 68, 4 + 10 },
    { "Sly Joker +50 chips on pair", { J(JOKER_TYPE_SLY_JOKER) },     "7S 7H", "", 24 + 50, 2 },
    { "Wily Joker +100 on trips",    { J(JOKER_TYPE_WILY_JOKER) },    "7S 7H 7D", "", 51 + 100, 3 },
    { "Clever Joker +80 two pair", { J(JOKER_TYPE_CLEVER_JOKER) }, "7S 7H 5D 5C", "", 44 + 80, 2 },
    { "Devious Joker +100 straight", { J(JOKER_TYPE_DEVIOUS_JOKER) }, "5S 6H 7D 8C 9S", "", 65 + 100, 4 },
    { "Crafty Joker +80 flush",      { J(JOKER_TYPE_CRAFTY_JOKER) },  "2S 5S 7S 9S KS", "", 68 + 80, 4 },
    { "Half Joker +20 (<=3 cards)",  { J(JOKER_TYPE_HALF_JOKER) },    "7S 7H", "", 24, 2 + 20 },
    { "Half Joker: 4 cards",         { J(JOKER_TYPE_HALF_JOKER) },    "7S 7H 5D 5C", "", 44, 2 },
    { "Joker Stencil x(empty slots)",{ J(JOKER_TYPE_JOKER_STENCIL) }, "7S 7H", "", 24, 2 * 5 },
    { "Four Fingers: 4-card flush",  { J(JOKER_TYPE_FOUR_FINGERS) },  "2S 5S 7S 9S", "", 35 + 23, 4 },
    { "Four Fingers: 4-card straight", { J(JOKER_TYPE_FOUR_FINGERS) },"5S 6H 7D 8C", "", 30 + 26, 4 },
    { "Mime retriggers held steel",  { J(JOKER_TYPE_MIME) },          "AS", "KH/steel", 16, 2.25 },
    { "Banner +30 chips per discard",{ J(JOKER_TYPE_BANNER) },        "7S 7H", "", 24 + 90, 2 },
    { "Banner: no discards left",    { J(JOKER_TYPE_BANNER) },        "7S 7H", "", 24, 2, .discards = -1 },
    { "Mystic Summit +15 at 0 discards", { J(JOKER_TYPE_MYSTIC_SUMMIT) }, "7S 7H", "", 24, 2 + 15, .discards = -1 },
    { "Mystic Summit: discards left",{ J(JOKER_TYPE_MYSTIC_SUMMIT) }, "7S 7H", "", 24, 2 },
    { "Misprint +0..23 mult",        { J(JOKER_TYPE_MISPRINT) },      "7S 7H", "", 24, 2, .mult_hi = 2 + 23 },
    { "Dusk retriggers on last hand",{ J(JOKER_TYPE_DUSK) },          "AS", "", 5 + 22, 1, .hands_left = -1 },
    { "Dusk: not the last hand",     { J(JOKER_TYPE_DUSK) },          "AS", "", 16, 1 },
    { "Raised Fist doubles lowest held", { J(JOKER_TYPE_RAISED_FIST) }, "AS", "3H 9D", 16, 1 + 6 },
    { "Fibonacci +8 per A/2/3/5/8",  { J(JOKER_TYPE_FIBONACCI) },     "5S 5H", "", 20, 2 + 16 },
    { "Fibonacci: a 7 does nothing", { J(JOKER_TYPE_FIBONACCI) },     "7S 7H", "", 24, 2 },
    { "Steel Joker X0.2 per steel in deck", { J(JOKER_TYPE_STEEL_JOKER) }, "AS", "", 16, 1.4, .deck = "2H/steel 3H/steel" },
    { "Scary Face +30 per face",     { J(JOKER_TYPE_SCARY_FACE) },    "KS KH", "", 30 + 60, 2 },
    { "Abstract Joker +3 per joker", { J(JOKER_TYPE_ABSTRACT_JOKER) },"7S 7H", "", 24, 2 + 3 },
    { "Abstract Joker with 3 jokers",{ J(JOKER_TYPE_ABSTRACT_JOKER), J(JOKER_TYPE_JOKER), J(JOKER_TYPE_JOKER) }, "7S 7H", "", 24, 2 + 9 + 8 },
    { "Hack retriggers 2-5",         { J(JOKER_TYPE_HACK) },          "3S 3H", "", 10 + 12, 2 },
    { "Hack: a 6 does not",          { J(JOKER_TYPE_HACK) },          "6S 6H", "", 10 + 12, 2 },
    { "Gros Michel +15 mult",        { J(JOKER_TYPE_GROS_MICHEL) },   "7S 7H", "", 24, 2 + 15 },
    { "Even Steven +4 per even",     { J(JOKER_TYPE_EVEN_STEVEN) },   "8S 8H", "", 26, 2 + 8 },
    { "Even Steven: a 7 does not",   { J(JOKER_TYPE_EVEN_STEVEN) },   "7S 7H", "", 24, 2 },
    { "Odd Todd +31 per odd",        { J(JOKER_TYPE_ODD_TODD) },      "7S 7H", "", 24 + 62, 2 },
    { "Odd Todd: ace counts as odd", { J(JOKER_TYPE_ODD_TODD) },      "AS AH", "", 32 + 62, 2 },
    { "Scholar +20 chips +4 mult per ace", { J(JOKER_TYPE_SCHOLAR) }, "AS AH", "", 32 + 40, 2 + 8 },
    { "Supernova +1 (first pair)",   { J(JOKER_TYPE_SUPERNOVA) },     "7S 7H", "", 24, 2 + 1 },
    { "Blackboard x3 all black held",{ J(JOKER_TYPE_BLACKBOARD) },    "AH", "2S 3C", 16, 3 },
    { "Blackboard: a heart held",    { J(JOKER_TYPE_BLACKBOARD) },    "AH", "2S 3H", 16, 1 },
    { "Blackboard: empty hand",      { J(JOKER_TYPE_BLACKBOARD) },    "AH", "", 16, 3 },
    { "Flower Pot x3 four suits",    { J(JOKER_TYPE_FLOWERPOT) },     "7S 7H 7D 7C", "", 88, 7 * 3 },
    { "Flower Pot: only three suits",{ J(JOKER_TYPE_FLOWERPOT) },     "7S 7H 7D 7D", "", 88, 7 },
    { "Seeing Double x2 club + other", { J(JOKER_TYPE_SEEING_DOUBLE) }, "7S 7C", "", 24, 2 * 2 },
    { "Seeing Double: no club",      { J(JOKER_TYPE_SEEING_DOUBLE) }, "7S 7H", "", 24, 2 },
    { "Bootstraps +2 per $5",        { J(JOKER_TYPE_BOOTSTRAPS) },    "7S 7H", "", 24, 2 + 8, .dollars = 20 },
    { "Bootstraps: under $5",        { J(JOKER_TYPE_BOOTSTRAPS) },    "7S 7H", "", 24, 2, .dollars = 4 },
    { "Stone Joker +25 per stone in deck", { J(JOKER_TYPE_STONE_JOKER) }, "AS", "", 16 + 50, 1, .deck = "2H/stone 3H/stone" },
    { "Glass Joker X1.75 after one shatter", { JP(JOKER_TYPE_GLASS_JOKER, 175) }, "AS", "", 16, 1.75 },
    { "Cavendish x3",                { J(JOKER_TYPE_CAVENDISH) },     "7S 7H", "", 24, 2 * 3 },
    { "Baron x1.5 per king held",    { J(JOKER_TYPE_BARON) },         "AS", "KH KD", 16, 2.25 },
    { "Baron: no king held",         { J(JOKER_TYPE_BARON) },         "AS", "QH", 16, 1 },
    { "Shoot the Moon +13 per queen held", { J(JOKER_TYPE_SHOOT_THE_MOON) }, "AS", "QH QD", 16, 1 + 26 },
    { "Triboulet x2 per king/queen", { J(JOKER_TYPE_TRIBOULET) },     "KS KH", "", 30, 2 * 4 },
    { "Smiley Face +5 per face",     { J(JOKER_TYPE_SMILEY_FACE) },   "KS KH", "", 30, 2 + 10 },
    { "Arrowhead +50 chips per spade", { J(JOKER_TYPE_ARROWHEAD) },   "7S 7H", "", 24 + 50, 2 },
    { "Onyx Agate +7 mult per club", { J(JOKER_TYPE_ONYX_AGATE) },    "7C 7H", "", 24, 2 + 7 },
    { "Rough Gem pays $1 per diamond", { J(JOKER_TYPE_ROUGH_GEM) },   "7D 7D", "", 24, 2, .money = 2 },
    { "Walkie Talkie 10s and 4s",    { J(JOKER_TYPE_WALKIE_TALKIE) }, "4S 4H", "", 18 + 20, 2 + 8 },
    { "Photograph: first face x2",   { J(JOKER_TYPE_PHOTOGRAPH) },    "KS KH", "", 30, 2 * 2 },
    { "Stuntman +250 chips",         { J(JOKER_TYPE_STUNTMAN) },      "AS", "", 16 + 250, 1 },
    { "The Duo x2 on a pair",        { J(JOKER_TYPE_THE_DUO) },       "7S 7H", "", 24, 2 * 2 },
    { "The Trio x3 on trips",        { J(JOKER_TYPE_THE_TRIO) },      "7S 7H 7D", "", 51, 3 * 3 },
    { "The Family x4 on quads",      { J(JOKER_TYPE_THE_FAMILY) },    "7S 7H 7D 7C", "", 88, 7 * 4 },
    { "The Order x3 on straight",    { J(JOKER_TYPE_THE_ORDER) },     "5S 6H 7D 8C 9S", "", 65, 4 * 3 },
    { "The Tribe x2 on flush",       { J(JOKER_TYPE_THE_TRIBE) },     "2S 5S 7S 9S KS", "", 68, 4 * 2 },
    { "The Duo: high card",          { J(JOKER_TYPE_THE_DUO) },       "AS", "", 16, 1 },
    { "Acrobat x3 on the final hand",{ J(JOKER_TYPE_ACROBAT) },       "AS", "", 16, 3, .hands_left = -1 },
    { "Acrobat: not the final hand", { J(JOKER_TYPE_ACROBAT) },       "AS", "", 16, 1 },
    { "Sock and Buskin retriggers faces", { J(JOKER_TYPE_SOCK_AND_BUSKIN) }, "KS KH", "", 10 + 40, 2 },
    { "Hanging Chad: first card three times", { J(JOKER_TYPE_HANGING_CHAD) }, "7S 7H", "", 10 + 21 + 7, 2 },
    { "Smeared Joker: black suits merge", { J(JOKER_TYPE_SMEARED_JOKER) }, "2S 5C 7S 9C KS", "", 68, 4 },
    { "Shortcut: gapped straight",   { J(JOKER_TYPE_SHORTCUT) },      "3S 5H 7D 8C 9S", "", 30 + 32, 4 },
    { "Splash: every card scores",   { J(JOKER_TYPE_SPLASH) },        "7S 7H 2D", "", 26, 2 },
    { "No Splash: kicker is idle",   NOJ,                             "7S 7H 2D", "", 24, 2 },
    { "Pareidolia: all cards are faces", { J(JOKER_TYPE_PAREIDOLIA), J(JOKER_TYPE_SCARY_FACE) }, "7S 7H", "", 24 + 60, 2 },
    { "Mime + Blueprint: held steel x1.5 three times", { J(JOKER_TYPE_BLUEPRINT), J(JOKER_TYPE_MIME) }, "AS", "KH/steel", 16, 3.375 },
    { "Hack + red seal stack",       { J(JOKER_TYPE_HACK) },          "3S/redseal 3H", "", 10 + 3 * 3 + 6, 2 },
    { "Dusk + red seal on final hand", { J(JOKER_TYPE_DUSK) },        "AS/redseal", "", 5 + 3 * 11, 1, .hands_left = -1 },
    { "Blueprint copies a retrigger joker", { J(JOKER_TYPE_BLUEPRINT), J(JOKER_TYPE_HACK) }, "3S 3H", "", 10 + 3 * 3 + 3 * 3, 2 },
    { "Blueprint cannot copy Egg (incompatible)", { J(JOKER_TYPE_BLUEPRINT), J(JOKER_TYPE_EGG) }, "7S 7H", "", 24, 2 },
    { "Blueprint at the end copies nothing", { J(JOKER_TYPE_JOKER), J(JOKER_TYPE_BLUEPRINT) }, "7S 7H", "", 24, 2 + 4 },
    { "Blue Joker +2 chips per deck card", { J(JOKER_TYPE_BLUE_JOKER) }, "7S 7H", "", 24 + 2 * 52, 2 },
    { "Baseball Card x1.5 per uncommon", { J(JOKER_TYPE_BASEBALL_CARD), J(JOKER_TYPE_MIME) }, "7S 7H", "", 24, 2 * 1.5 },
    { "Lucky Cat x1.75",             { JP(JOKER_TYPE_LUCKY_CAT, 175) }, "7S 7H", "", 24, 2 * 1.75 },
    { "Madness x1.5",                { JP(JOKER_TYPE_MADNESS, 150) }, "7S 7H", "", 24, 2 * 1.5 },
    { "Swashbuckler: sell value of the others", { J(JOKER_TYPE_SWASHBUCKLER), J(JOKER_TYPE_JOKER) }, "7S 7H", "", 24, 2 + 4 + 1 },
    { "Ride the Bus: no face -> streak", { JP(JOKER_TYPE_RIDE_THE_BUS, 3) }, "7S 7H", "", 24, 2 + 4 },
    { "Ride the Bus: a face resets", { JP(JOKER_TYPE_RIDE_THE_BUS, 3) }, "KS KH", "", 30, 2 },
    { "Green Joker +1 per hand played", { JP(JOKER_TYPE_GREEN_JOKER, 4) }, "7S 7H", "", 24, 2 + 5 },
    { "Flash Card +mult", { JP(JOKER_TYPE_FLASH_CARD, 6) }, "7S 7H", "", 24, 2 + 6 },
    { "Bull +2 chips per dollar",    { J(JOKER_TYPE_BULL) },          "7S 7H", "", 24 + 20, 2, .dollars = 10 },
    { "Card Sharp x3 on a repeated hand", { J(JOKER_TYPE_CARD_SHARP) }, "7S 7H", "", 24, 2, .hands_played = 0 },
    { "Half + Joker stack",          { J(JOKER_TYPE_HALF_JOKER), J(JOKER_TYPE_JOKER) }, "7S 7H", "", 24, 2 + 20 + 4 },
    { "Joker edition foil +50 chips",{ JE(JOKER_TYPE_JOKER, CARD_EDITION_FOIL) }, "7S 7H", "", 24 + 50, 2 + 4 },
    { "Joker edition holo +10 mult", { JE(JOKER_TYPE_JOKER, CARD_EDITION_HOLOGRAPHIC) }, "7S 7H", "", 24, 2 + 4 + 10 },
    { "Joker edition poly x1.5",     { JE(JOKER_TYPE_JOKER, CARD_EDITION_POLYCHROME) }, "7S 7H", "", 24, (2 + 4) * 1.5 },
    { "Blueprint copies the joker to its right", { J(JOKER_TYPE_BLUEPRINT), J(JOKER_TYPE_JOKER) }, "7S 7H", "", 24, 2 + 8 },
    { "Brainstorm copies the leftmost", { J(JOKER_TYPE_JOKER), J(JOKER_TYPE_BRAINSTORM) }, "7S 7H", "", 24, 2 + 8 },
    { "Blueprint -> Brainstorm -> Joker chain", { J(JOKER_TYPE_JOKER), J(JOKER_TYPE_BLUEPRINT), J(JOKER_TYPE_BRAINSTORM) }, "7S 7H", "", 24, 2 + 4 + 4 + 4 },

    // ---- round 2: the scaling jokers (counters x100 for X-mult, plain chips otherwise), one hand each ----
    { "Vampire (1.0.1f): +X0.1 per enhanced SCORING card; the 3 non-scoring ones stay", { JP(JOKER_TYPE_VAMPIRE, 100) }, "7S/bonus 7H/mult 2D/bonus 3D/mult 9C/bonus", "", 24, 2 * 1.2 },
    { "Vampire: nothing enhanced, stays X1", { J(JOKER_TYPE_VAMPIRE) }, "7S 7H", "", 24, 2 },
    { "Vampire + Blueprint: the copy scores, it does not grow", { J(JOKER_TYPE_BLUEPRINT), JP(JOKER_TYPE_VAMPIRE, 100) }, "7S/bonus 7H/mult 2D/bonus 3D/mult 9C/bonus", "", 24, 2 * 1.2 * 1.2 },
    { "Hologram X2.25", { JP(JOKER_TYPE_HOLOGRAM, 225) }, "7S 7H", "", 24, 2 * 2.25 },
    { "Hologram + Blueprint", { J(JOKER_TYPE_BLUEPRINT), JP(JOKER_TYPE_HOLOGRAM, 150) }, "7S 7H", "", 24, 2 * 1.5 * 1.5 },
    { "Obelisk grows when the hand is not the most played", { JP(JOKER_TYPE_OBELISK, 130) }, "7S 7H", "", 24, 2 * 1.5, .prior_hand = GAME_POKER_HAND_THREE_OF_A_KIND, .prior_played = 5 },
    { "Obelisk: a tie is not 'most played'", { JP(JOKER_TYPE_OBELISK, 130) }, "7S 7H", "", 24, 2 * 1.5, .prior_hand = GAME_POKER_HAND_THREE_OF_A_KIND, .prior_played = 1 },
    { "Obelisk resets on the strictly most played hand", { JP(JOKER_TYPE_OBELISK, 150) }, "7S 7H", "", 24, 2 },
    { "Obelisk + Blueprint: the copy does not grow", { J(JOKER_TYPE_BLUEPRINT), JP(JOKER_TYPE_OBELISK, 130) }, "7S 7H", "", 24, 2 * 1.5 * 1.5, .prior_hand = GAME_POKER_HAND_THREE_OF_A_KIND, .prior_played = 5 },
    { "Obelisk + Blueprint: the copy does not reset, it shows the reset value", { J(JOKER_TYPE_BLUEPRINT), JP(JOKER_TYPE_OBELISK, 150) }, "7S 7H", "", 24, 2 },
    { "Campfire X1.5", { JP(JOKER_TYPE_CAMPFIRE, 150) }, "7S 7H", "", 24, 2 * 1.5 },
    { "Hit the Road X2", { JP(JOKER_TYPE_HIT_THE_ROAD, 200) }, "7S 7H", "", 24, 2 * 2 },
    { "Hit the Road + Blueprint", { J(JOKER_TYPE_BLUEPRINT), JP(JOKER_TYPE_HIT_THE_ROAD, 150) }, "7S 7H", "", 24, 2 * 1.5 * 1.5 },
    { "Constellation X1.5", { JP(JOKER_TYPE_CONSTELLATION, 150) }, "7S 7H", "", 24, 2 * 1.5 },
    { "Canio X3", { JP(JOKER_TYPE_CANIO, 300) }, "7S 7H", "", 24, 2 * 3 },
    { "Yorick X3", { JP(JOKER_TYPE_YORICK, 300) }, "7S 7H", "", 24, 2 * 3 },
    { "Yorick at X1 scores nothing", { J(JOKER_TYPE_YORICK) }, "7S 7H", "", 24, 2 },
    { "Erosion: +4 Mult per card below 52 (2 cards left)", { J(JOKER_TYPE_EROSION) }, "7S 7H", "", 24, 2 + 4 * 50 },
    { "Erosion: 50 cards in the full deck", { J(JOKER_TYPE_EROSION) }, "7S 7H", "", 24, 2 + 8, .deck = TWOS_48 },
    { "Erosion: exactly 52 cards gives nothing", { J(JOKER_TYPE_EROSION) }, "7S 7H", "", 24, 2, .deck = TWOS_50 },
    { "Erosion: more than 52 cards never goes negative", { J(JOKER_TYPE_EROSION) }, "7S 7H", "", 24, 2, .deck = TWOS_51 },
    { "Erosion on the Abandoned Deck counts from 40", { J(JOKER_TYPE_EROSION) }, "7S 7H", "", 24, 2 + 4 * 38, .deck_type = DECK_ABANDONED },
    { "Erosion on the Abandoned Deck at 40 cards", { J(JOKER_TYPE_EROSION) }, "7S 7H", "", 24, 2, .deck_type = DECK_ABANDONED, .deck = TWOS_38 },
    { "Erosion + Blueprint", { J(JOKER_TYPE_BLUEPRINT), J(JOKER_TYPE_EROSION) }, "7S 7H", "", 24, 2 + 200 + 200 },
    { "Loyalty Card: the 6th hand is X4", { JP(JOKER_TYPE_LOYALTY_CARD, 0) }, "7S 7H", "", 24, 2 * 4 },
    { "Loyalty Card: 5 remaining goes to 4, no bonus", { JP(JOKER_TYPE_LOYALTY_CARD, 5) }, "7S 7H", "", 24, 2 },
    { "Loyalty Card: 1 remaining goes to 0, no bonus yet", { JP(JOKER_TYPE_LOYALTY_CARD, 1) }, "7S 7H", "", 24, 2 },
    { "Loyalty Card + Blueprint on the 6th hand", { J(JOKER_TYPE_BLUEPRINT), JP(JOKER_TYPE_LOYALTY_CARD, 0) }, "7S 7H", "", 24, 2 * 4 * 4 },
    { "Runner: +0 chips, no Straight", { J(JOKER_TYPE_RUNNER) }, "7S 7H", "", 24, 2 },
    { "Runner: +15 on a Straight", { J(JOKER_TYPE_RUNNER) }, "5S 6H 7D 8C 9S", "", 65 + 15, 4 },
    { "Runner: a Straight Flush contains a Straight", { J(JOKER_TYPE_RUNNER) }, "5S 6S 7S 8S 9S", "", 135 + 15, 8 },
    { "Runner: a Flush is not a Straight", { J(JOKER_TYPE_RUNNER) }, "2S 5S 7S 9S KS", "", 68, 4 },
    { "Runner + Shortcut: a gapped Straight", { J(JOKER_TYPE_SHORTCUT), J(JOKER_TYPE_RUNNER) }, "3S 5H 7D 8C 9S", "", 62 + 15, 4 },
    { "Runner + Blueprint: the copy adds, it does not grow", { J(JOKER_TYPE_BLUEPRINT), J(JOKER_TYPE_RUNNER) }, "5S 6H 7D 8C 9S", "", 65 + 15 + 15, 4 },
    { "Square Joker: exactly 4 cards gives +4 (starts at 0)", { J(JOKER_TYPE_SQUARE_JOKER) }, "7S 7H 5D 5C", "", 44 + 4, 2 },
    { "Square Joker: 4 cards played, 2 of them kickers", { J(JOKER_TYPE_SQUARE_JOKER) }, "7S 7H 2D 3C", "", 24 + 4, 2 },
    { "Square Joker: 3 cards give nothing (keeps base 0)", { J(JOKER_TYPE_SQUARE_JOKER) }, "7S 7H 7D", "", 51, 3 },
    { "Square Joker: 5 cards give nothing (keeps base 0)", { J(JOKER_TYPE_SQUARE_JOKER) }, "7S 7H 7D 5C 5H", "", 71, 4 },
    { "Square Joker keeps what it has (16 +4)", { JP(JOKER_TYPE_SQUARE_JOKER, 16) }, "7S 7H 5D 5C", "", 44 + 20, 2 },
    { "Square Joker + Blueprint", { J(JOKER_TYPE_BLUEPRINT), J(JOKER_TYPE_SQUARE_JOKER) }, "7S 7H 5D 5C", "", 44 + 4 + 4, 2 },
    { "Wee Joker: +8 per scored 2 (starts at 0)", { J(JOKER_TYPE_WEE_JOKER) }, "2S 2H", "", 10 + 4 + 16, 2 },
    { "Wee Joker: a red-seal 2 triggers each time it scores", { J(JOKER_TYPE_WEE_JOKER) }, "2S/redseal 2H", "", 10 + 6 + 24, 2 },
    { "Wee Joker: a kicker 2 does not score (keeps base 0)", { J(JOKER_TYPE_WEE_JOKER) }, "7S 7H 2D", "", 24, 2 },
    { "Wee Joker + Splash: the kicker 2 scores", { J(JOKER_TYPE_SPLASH), J(JOKER_TYPE_WEE_JOKER) }, "7S 7H 2D", "", 24 + 2 + 8, 2 },
    { "Wee Joker + Blueprint: the copy does not grow twice", { J(JOKER_TYPE_BLUEPRINT), J(JOKER_TYPE_WEE_JOKER) }, "2S 2H", "", 10 + 4 + 16 + 16, 2 },
    { "Castle: stored chips", { JP2(JOKER_TYPE_CASTLE, 12, CARD_SUIT_SPADES) }, "7S 7H", "", 24 + 12, 2 },
    { "Castle + Blueprint", { J(JOKER_TYPE_BLUEPRINT), JP2(JOKER_TYPE_CASTLE, 12, CARD_SUIT_SPADES) }, "7S 7H", "", 24 + 24, 2 },
    { "Glass Joker + Blueprint", { J(JOKER_TYPE_BLUEPRINT), JP(JOKER_TYPE_GLASS_JOKER, 150) }, "7S 7H", "", 24, 2 * 1.5 * 1.5 },
};

static void add_glass_and_canio(void)
{
    struct Joker gj;
    memset(&gj, 0, sizeof(gj));
    gj.type = JOKER_TYPE_GLASS_JOKER;
    game_add_joker(&gj);

    struct Joker ca;
    memset(&ca, 0, sizeof(ca));
    ca.type = JOKER_TYPE_CANIO;
    game_add_joker(&ca);
}

static void run_consumable_event(int item_type, int sub_type)
{
    memset(&g_game_state.consumables, 0, sizeof(g_game_state.consumables));
    struct ConsumableItem *item = &g_game_state.consumables.items[0];
    item->type = item_type;
    if (item_type == ITEM_TYPE_TAROT)
    {
        item->tarot.type = sub_type;
    }
    else
    {
        item->spectral.type = sub_type;
    }
    g_game_state.consumables.item_count = 1;
    g_game_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    g_game_state.highlighted_item = 0;

    automated_event_set(AUTOMATED_EVENT_USE_TAROT, 0);
    for (int step = 0; step < 400000 && g_automated_event_stack_pos >= 0; step++)
    {
        automated_event_run();
    }
}

static void test_glass_joker_and_canio_destroy_paths(void)
{
    // 1. Hanged Man destroying 1 Glass Face card -> Glass Joker +X0.5 (150, game.lua:493), Canio +X1 (200)
    TEST_CASE();
    fresh_run(DECK_RED);
    add_glass_and_canio();
    g_game_state.selected_cards_count = add_cards("KS/glass", true);
    add_cards("2H 3D", false);
    run_consumable_event(ITEM_TYPE_TAROT, TAROT_TYPE_HANGED_MAN);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[0].param1, 175);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[1].param1, 200);
    TEST_ASSERT_EQ_INT(g_game_state.full_deck.card_count, 2);

    // 2. Hanged Man destroying 1 Glass non-face + 1 non-Glass face -> each grows exactly once
    TEST_CASE();
    fresh_run(DECK_RED);
    add_glass_and_canio();
    g_game_state.selected_cards_count = add_cards("7S/glass QH", true);
    add_cards("2C", false);
    run_consumable_event(ITEM_TYPE_TAROT, TAROT_TYPE_HANGED_MAN);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[0].param1, 175);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[1].param1, 200);
    TEST_ASSERT_EQ_INT(g_game_state.full_deck.card_count, 1);

    // 3. Immolate destroying 5 random cards in a hand of 5 Glass Kings -> +5*50 = 350, +5*100 = 600
    TEST_CASE();
    fresh_run(DECK_RED);
    add_glass_and_canio();
    add_cards("KS/glass KH/glass KD/glass KC/glass QS/glass", false);
    run_consumable_event(ITEM_TYPE_SPECTRAL, SPECTRAL_TYPE_IMMOLATE);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[0].param1, 100 + 5 * 75);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[1].param1, 100 + 5 * 100);
    TEST_ASSERT_EQ_INT(g_game_state.full_deck.card_count, 0);

    // 4. Familiar destroying 1 random Glass King (and creating 3 enhanced face cards)
    TEST_CASE();
    fresh_run(DECK_RED);
    add_glass_and_canio();
    add_cards("KS/glass KH/glass KD/glass", false);
    run_consumable_event(ITEM_TYPE_SPECTRAL, SPECTRAL_TYPE_FAMILIAR);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[0].param1, 175);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[1].param1, 200);
    TEST_ASSERT_EQ_INT(g_game_state.full_deck.card_count, 5);

    // 5. Grim destroying 1 random Glass King (and creating 2 enhanced Aces)
    TEST_CASE();
    fresh_run(DECK_RED);
    add_glass_and_canio();
    add_cards("KS/glass KH/glass KD/glass", false);
    run_consumable_event(ITEM_TYPE_SPECTRAL, SPECTRAL_TYPE_GRIM);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[0].param1, 175);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[1].param1, 200);
    TEST_ASSERT_EQ_INT(g_game_state.full_deck.card_count, 4);

    // 6. Incantation destroying 1 random Glass King (and creating 4 enhanced numbered cards)
    TEST_CASE();
    fresh_run(DECK_RED);
    add_glass_and_canio();
    add_cards("KS/glass KH/glass KD/glass", false);
    run_consumable_event(ITEM_TYPE_SPECTRAL, SPECTRAL_TYPE_INCANTATION);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[0].param1, 175);
    TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[1].param1, 200);
    TEST_ASSERT_EQ_INT(g_game_state.full_deck.card_count, 6);

    // 7. Glass shatter on play (AUTOMATED_EVENT_SCORE): play 5 Glass Kings across deterministic
    // seeds until at least one shatters, and verify both Glass Joker and Canio scale per shattered card.
    TEST_CASE();
    int total_shattered = 0;
    for (int attempt = 0; attempt < 20 && total_shattered == 0; attempt++)
    {
        g_settings.seed[0] = 'G';
        g_settings.seed[1] = 'L';
        g_settings.seed[2] = 'S';
        g_settings.seed[3] = (char)('0' + (attempt % 10));
        g_settings.seed[4] = (char)('A' + (attempt / 10));
        g_settings.seed[5] = '\0';
        g_settings.deck = DECK_RED;
        game_init_logic();
        game_start_ingame();
        automated_event_clear();
        g_game_state.hand.card_count = 0;
        g_game_state.full_deck.card_count = 0;

        add_glass_and_canio();
        g_game_state.selected_cards_count = add_cards("KS/glass KH/glass KD/glass KC/glass KS/glass", true);
        int deck_before = g_game_state.full_deck.card_count;
        g_game_state.score = 0;
        g_game_state.current_hands = 3;

        automated_event_set(AUTOMATED_EVENT_SCORE, 0);
        for (int step = 0; step < 400000 && g_game_state.score == 0.0 && g_automated_event_stack_pos >= 0; step++)
        {
            automated_event_run();
        }

        int shattered = deck_before - g_game_state.full_deck.card_count;
        TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[0].param1, 100 + 75 * shattered);
        TEST_ASSERT_EQ_INT(g_game_state.jokers.jokers[1].param1, 100 + 100 * shattered);
        total_shattered += shattered;
    }
    TEST_ASSERT(total_shattered > 0);
}

int test_game(void)
{
    g_test_failures = 0;

    for (size_t i = 0; i < sizeof(SCENARIOS) / sizeof(SCENARIOS[0]); i++)
    {
        const struct Scenario *s = &SCENARIOS[i];
        int money = 0;
        double score = play(s, &money);
        TEST_CASE();
        double lo = s->chips * s->mult, hi = s->chips * (s->mult_hi > 0 ? s->mult_hi : s->mult);
        if (score < lo - 1e-6 || score > hi + 1e-6 || money != s->money)
        {
            printf("FAIL scenario \"%s\": score %.0f (want %.0f = %.0f x %.0f), money %+d (want %+d)\n",
                   s->name, score, s->chips * s->mult, s->chips, s->mult, money, s->money);
            g_test_failures++;
        }
        g_test_assertions += 2;
    }

    test_glass_joker_and_canio_destroy_paths();

    if (g_test_failures == 0) printf("test_game: OK\n");
    return g_test_failures;
}
