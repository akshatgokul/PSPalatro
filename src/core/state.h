#pragma once

// core/state.h — portable game types shared by the PSP build and the host
// test suite. Must not include any platform (PSP) headers.

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#define _USE_MATH_DEFINES
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI    3.141592f
#endif

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define CLAMP(x, min, max) ((x) < (min) ? (min) : ((x) > (max) ? (max) : (x)))

struct Settings
{
    char archive_file_name[128];
    char seed[16];
    int hand_size;
    int hands;
    int discards;
    int wealth;
    int joker_slots;
    int consumable_slots;
    int shop_item_slots;
    int shop_booster_slots;
    bool audio;
    bool move_cards;
    bool overclock;
    int ante_score_scaling;
    int speed;
    int deck;
    int stake;
    bool high_contrast;     // load 8BitDeck_opt2.png (applies on next launch)
    bool unlock_all;        // all decks/stakes selectable; off = stakes unlock by winning
};

extern struct Settings g_settings;

#define CARD_RANK_2     0
#define CARD_RANK_3     1
#define CARD_RANK_4     2
#define CARD_RANK_5     3
#define CARD_RANK_6     4
#define CARD_RANK_7     5
#define CARD_RANK_8     6
#define CARD_RANK_9     7
#define CARD_RANK_10    8
#define CARD_RANK_JACK  9
#define CARD_RANK_QUEEN 10
#define CARD_RANK_KING  11
#define CARD_RANK_ACE   12

#define CARD_RANK_COUNT 13

extern const char *g_short_rank_name[CARD_RANK_COUNT];

#define CARD_SUIT_HEARTS    0
#define CARD_SUIT_CLUBS     1
#define CARD_SUIT_DIAMONDS  2
#define CARD_SUIT_SPADES    3

extern char *g_card_suits[4];

#define CARD_ENHANCEMENT_NONE   0
#define CARD_ENHANCEMENT_BONUS  1
#define CARD_ENHANCEMENT_MULT   2
#define CARD_ENHANCEMENT_WILD   3
#define CARD_ENHANCEMENT_GLASS  4
#define CARD_ENHANCEMENT_STEEL  5
#define CARD_ENHANCEMENT_STONE  6
#define CARD_ENHANCEMENT_GOLD   7
#define CARD_ENHANCEMENT_LUCKY  8
#define CARD_ENHANCEMENT_COUNT  9

extern const char *g_enhancement_names[CARD_ENHANCEMENT_COUNT];
extern const char *g_enhancement_hint[CARD_ENHANCEMENT_COUNT];

#define CARD_EDITION_BASE          0
#define CARD_EDITION_FOIL          1
#define CARD_EDITION_HOLOGRAPHIC   2
#define CARD_EDITION_POLYCHROME    3
#define CARD_EDITION_NEGATIVE      4
#define CARD_EDITION_COUNT         5

extern const char *g_edition_names[CARD_EDITION_COUNT];
extern const char *g_edition_hint[CARD_EDITION_COUNT];

#define CARD_SEAL_NONE      0
#define CARD_SEAL_GOLD      1
#define CARD_SEAL_RED       2
#define CARD_SEAL_BLUE      3
#define CARD_SEAL_PURPLE    4

struct DrawObject
{
    float x, y;
    float initial_x, initial_y;
    float final_x, final_y;

    float angle;
    float scale;
    float alpha;

    float white_factor;

    float r;
};

struct DebugInfo
{
    int audio_wait_read, audio_wait_write;
};

extern struct DebugInfo g_debug_info;

struct Card
{
    struct DrawObject draw;

    uint8_t rank;
    uint8_t suit;

    uint16_t extra_chips;

    uint8_t enhancement, edition, seal;

    bool selected;
    bool debuffed;
    bool face_down;
    bool played_this_ante;
    bool forced_selection;
    bool perma_debuff;              // Double or Nothing: scored cards stay debuffed for the run (saved in the played_this_ante byte)
};

#define MAX_CARDS  1024

struct Cards
{
    struct Card cards[MAX_CARDS];
    uint16_t    card_count;
};

struct CardIndex
{
    struct Card *card;
    int index;
};

struct CardReferences
{
    struct Card *cards[MAX_CARDS];
    uint16_t    card_count;
};

#define JOKER_TYPE_JOKER                0
#define JOKER_TYPE_GREEDY_JOKER          1
#define JOKER_TYPE_LUSTY_JOKER          2
#define JOKER_TYPE_WRATHFUL_JOKER       3
#define JOKER_TYPE_GLUTTONOUS_JOKER     4
#define JOKER_TYPE_JOLLY_JOKER          5
#define JOKER_TYPE_ZANY_JOKER           6
#define JOKER_TYPE_MAD_JOKER            7
#define JOKER_TYPE_CRAZY_JOKER          8
#define JOKER_TYPE_DROLL_JOKER          9
#define JOKER_TYPE_SLY_JOKER            10
#define JOKER_TYPE_WILY_JOKER           11
#define JOKER_TYPE_CLEVER_JOKER         12
#define JOKER_TYPE_DEVIOUS_JOKER        13
#define JOKER_TYPE_CRAFTY_JOKER         14
#define JOKER_TYPE_HALF_JOKER           15
#define JOKER_TYPE_JOKER_STENCIL         16
#define JOKER_TYPE_FOUR_FINGERS          17
#define JOKER_TYPE_MIME                  18
#define JOKER_TYPE_CREDIT_CARD           19
#define JOKER_TYPE_CEREMONIAL_DAGGER     20
#define JOKER_TYPE_BANNER               21
#define JOKER_TYPE_MYSTIC_SUMMIT        22
#define JOKER_TYPE_MARBLE_JOKER         23
#define JOKER_TYPE_LOYALTY_CARD          24
#define JOKER_TYPE_8_BALL                25
#define JOKER_TYPE_MISPRINT             26
#define JOKER_TYPE_DUSK                  27
#define JOKER_TYPE_RAISED_FIST          28
#define JOKER_TYPE_CHAOS_THE_CLOWN      29
#define JOKER_TYPE_FIBONACCI            30
#define JOKER_TYPE_STEEL_JOKER          31
#define JOKER_TYPE_SCARY_FACE            32
#define JOKER_TYPE_ABSTRACT_JOKER       33
#define JOKER_TYPE_DELAYED_GRAT          34
#define JOKER_TYPE_HACK                  35
#define JOKER_TYPE_PAREIDOLIA            36
#define JOKER_TYPE_GROS_MICHEL           37
#define JOKER_TYPE_EVEN_STEVEN           38
#define JOKER_TYPE_ODD_TODD              39
#define JOKER_TYPE_SCHOLAR               40
#define JOKER_TYPE_BUSINESS_CARD         41
#define JOKER_TYPE_SUPERNOVA             42
#define JOKER_TYPE_RIDE_THE_BUS          43
#define JOKER_TYPE_SPACE_JOKER           44
#define JOKER_TYPE_EGG                   45
#define JOKER_TYPE_BURGLAR               46
#define JOKER_TYPE_BLACKBOARD            47
#define JOKER_TYPE_RUNNER               48
#define JOKER_TYPE_ICE_CREAM             49
#define JOKER_TYPE_DNA                   50
#define JOKER_TYPE_SPLASH                51
#define JOKER_TYPE_BLUE_JOKER            52
#define JOKER_TYPE_SIXTH_SENSE           53
#define JOKER_TYPE_CONSTELLATION         54
#define JOKER_TYPE_HIKER                 55
#define JOKER_TYPE_FACELESS_JOKER        56
#define JOKER_TYPE_GREEN_JOKER           57
#define JOKER_TYPE_SUPERPOSITION         58
#define JOKER_TYPE_TO_DO_LIST            59
#define JOKER_TYPE_CAVENDISH             60
#define JOKER_TYPE_CARD_SHARP            61
#define JOKER_TYPE_RED_CARD              62
#define JOKER_TYPE_MADNESS               63
#define JOKER_TYPE_SQUARE_JOKER          64
#define JOKER_TYPE_SEANCE                65
#define JOKER_TYPE_RIFF_RAFF             66
#define JOKER_TYPE_VAMPIRE               67
#define JOKER_TYPE_SHORTCUT              68
#define JOKER_TYPE_HOLOGRAM              69
#define JOKER_TYPE_VAGABOND              70
#define JOKER_TYPE_BARON                 71
#define JOKER_TYPE_CLOUD_9               72
#define JOKER_TYPE_ROCKET                73
#define JOKER_TYPE_OBELISK               74
#define JOKER_TYPE_MIDAS_MASK            75
#define JOKER_TYPE_LUCHADOR              76
#define JOKER_TYPE_PHOTOGRAPH            77
#define JOKER_TYPE_GIFT_CARD             78
#define JOKER_TYPE_TURTLE_BEAN           79
#define JOKER_TYPE_EROSION               80
#define JOKER_TYPE_RESERVED_PARKING      81
#define JOKER_TYPE_MAIL_IN_REBATE        82
#define JOKER_TYPE_TO_THE_MOON           83
#define JOKER_TYPE_HALLUCINATION         84
#define JOKER_TYPE_FORTUNE_TELLER        85
#define JOKER_TYPE_JUGGLER               86
#define JOKER_TYPE_DRUNKARD              87
#define JOKER_TYPE_STONE_JOKER           88
#define JOKER_TYPE_GOLDEN_JOKER          89
#define JOKER_TYPE_LUCKY_CAT              90
#define JOKER_TYPE_BASEBALL_CARD         91
#define JOKER_TYPE_BULL                  92
#define JOKER_TYPE_DIET_COLA             93
#define JOKER_TYPE_TRADING_CARD          94
#define JOKER_TYPE_FLASH_CARD            95
#define JOKER_TYPE_POPCORN               96
#define JOKER_TYPE_SPARE_TROUSERS        97
#define JOKER_TYPE_ANCIENT_JOKER         98
#define JOKER_TYPE_RAMEN                 99
#define JOKER_TYPE_WALKIE_TALKIE         100
#define JOKER_TYPE_SELTZER               101
#define JOKER_TYPE_CASTLE                102
#define JOKER_TYPE_SMILEY_FACE           103
#define JOKER_TYPE_CAMPFIRE              104
#define JOKER_TYPE_GOLDEN_TICKET         105
#define JOKER_TYPE_MR_BONES              106
#define JOKER_TYPE_ACROBAT               107
#define JOKER_TYPE_SOCK_AND_BUSKIN       108
#define JOKER_TYPE_SWASHBUCKLER          109
#define JOKER_TYPE_TROUBADOUR            110
#define JOKER_TYPE_CERTIFICATE           111
#define JOKER_TYPE_SMEARED_JOKER        112
#define JOKER_TYPE_THROWBACK             113
#define JOKER_TYPE_HANGING_CHAD          114
#define JOKER_TYPE_ROUGH_GEM             115
#define JOKER_TYPE_BLOODSTONE            116
#define JOKER_TYPE_ARROWHEAD             117
#define JOKER_TYPE_ONYX_AGATE            118
#define JOKER_TYPE_GLASS_JOKER           119
#define JOKER_TYPE_SHOWMAN               120
#define JOKER_TYPE_FLOWERPOT             121
#define JOKER_TYPE_BLUEPRINT             122
#define JOKER_TYPE_WEE_JOKER             123
#define JOKER_TYPE_MERRY_ANDY            124
#define JOKER_TYPE_OOPS_ALL_6S           125
#define JOKER_TYPE_THE_IDOL              126
#define JOKER_TYPE_SEEING_DOUBLE         127
#define JOKER_TYPE_MATADOR               128
#define JOKER_TYPE_HIT_THE_ROAD          129
#define JOKER_TYPE_THE_DUO               130
#define JOKER_TYPE_THE_TRIO              131
#define JOKER_TYPE_THE_FAMILY            132
#define JOKER_TYPE_THE_ORDER             133
#define JOKER_TYPE_THE_TRIBE             134
#define JOKER_TYPE_STUNTMAN              135
#define JOKER_TYPE_INVISIBLE_JOKER       136
#define JOKER_TYPE_BRAINSTORM            137
#define JOKER_TYPE_SATELLITE             138
#define JOKER_TYPE_SHOOT_THE_MOON         139
#define JOKER_TYPE_DRIVERS_LICENSE       140
#define JOKER_TYPE_CARTOMANCER           141
#define JOKER_TYPE_ASTRONOMER             142
#define JOKER_TYPE_BURNT_JOKER           143
#define JOKER_TYPE_BOOTSTRAPS            144
#define JOKER_TYPE_CANIO                 145
#define JOKER_TYPE_TRIBOULET             146
#define JOKER_TYPE_YORICK                 147
#define JOKER_TYPE_CHICOT                148
#define JOKER_TYPE_PARKEO                149

#define JOKER_TYPE_COUNT                 150

#define JOKER_RARITY_COMMON             0
#define JOKER_RARITY_UNCOMMON           1
#define JOKER_RARITY_RARE               2
#define JOKER_RARITY_LEGENDARY          3

#define JOKER_RARITY_COUNT              4

extern const char *g_rarity_hint[JOKER_RARITY_COUNT];

#define HINT_JOKER_TYPE_LENGTH          6

struct JokerType
{
    uint16_t type;
    char *name;
    int value;
    int rarity;
    bool enabled;
    int u, v;
    const char *hint_lines[HINT_JOKER_TYPE_LENGTH];
};

extern struct JokerType g_joker_types[JOKER_TYPE_COUNT];

struct Joker
{
    struct DrawObject draw;

    uint8_t type;
    uint8_t edition;

    int param1;
    int param2;                 // second counter (Yorick discards left, Castle suit); see core/jokers.h

    int value;
    int sell_bonus;

    bool debuffed;
    bool face_down;

    // Stake stickers (v1.0.1o)
    bool eternal;
    bool perishable;
    int perish_tally;
    bool rental;
    bool pinned;                // challenge joker: stays leftmost, cannot be reordered
};

#define MAX_JOKERS  1024

struct Jokers
{
    struct Joker jokers[MAX_JOKERS];
    uint16_t joker_count;
    uint16_t negative_count;
};

#define PLANET_TYPE_PLUTO       0
#define PLANET_TYPE_MERCURY     1
#define PLANET_TYPE_URANUS      2
#define PLANET_TYPE_VENUS       3
#define PLANET_TYPE_SATURN      4
#define PLANET_TYPE_JUPITER     5
#define PLANET_TYPE_EARTH       6
#define PLANET_TYPE_MARS        7
#define PLANET_TYPE_NEPTUNE     8
#define PLANET_TYPE_PLANET_X    9
#define PLANET_TYPE_CERES       10
#define PLANET_TYPE_ERIS        11

#define PLANET_TYPE_COUNT       12

#define HINT_PLANET_TYPE_LENGTH  4

struct PlanetType
{
    uint16_t type;
    const char *name;
    uint16_t poker_hand;
    int mult, chips;
    int u, v;
};

extern struct PlanetType g_planet_types[PLANET_TYPE_COUNT];

struct Planet
{
    struct DrawObject draw;
    uint8_t type;
    int edition;
    int sell_bonus;
};

#define TAROT_TYPE_FOOL             0
#define TAROT_TYPE_MAGICIAN         1
#define TAROT_TYPE_PRIESTESS        2
#define TAROT_TYPE_EMPRESS          3
#define TAROT_TYPE_EMPEROR          4
#define TAROT_TYPE_HIEROPHANT       5
#define TAROT_TYPE_LOVERS           6
#define TAROT_TYPE_CHARIOT          7
#define TAROT_TYPE_JUSTICE          8
#define TAROT_TYPE_HERMIT           9
#define TAROT_TYPE_WHEEL_FORTUNE    10
#define TAROT_TYPE_STRENGTH         11
#define TAROT_TYPE_HANGED_MAN       12
#define TAROT_TYPE_DEATH            13
#define TAROT_TYPE_TEMPERANCE       14
#define TAROT_TYPE_DEVIL            15
#define TAROT_TYPE_TOWER            16
#define TAROT_TYPE_STAR             17
#define TAROT_TYPE_MOON             18
#define TAROT_TYPE_SUN              19
#define TAROT_TYPE_JUDGEMENT        20
#define TAROT_TYPE_WORLD            21

#define TAROT_TYPE_COUNT            22

#define HINT_TAROT_TYPE_LENGTH      4

struct TarotType
{
    uint8_t type;
    const char *name;
    int min_targets, max_targets;
    int u, v;
    const char *hint_lines[HINT_TAROT_TYPE_LENGTH];
};

extern struct TarotType g_tarot_types[TAROT_TYPE_COUNT];

struct Tarot
{
    struct DrawObject draw;
    uint8_t type;
    int edition;
    int sell_bonus;
};

#define SPECTRAL_TYPE_FAMILIAR      0
#define SPECTRAL_TYPE_GRIM          1
#define SPECTRAL_TYPE_INCANTATION   2
#define SPECTRAL_TYPE_TALISMAN      3
#define SPECTRAL_TYPE_AURA          4
#define SPECTRAL_TYPE_WRAITH        5
#define SPECTRAL_TYPE_SIGIL         6
#define SPECTRAL_TYPE_OUIJA         7
#define SPECTRAL_TYPE_ECTOPLASM     8
#define SPECTRAL_TYPE_IMMOLATE      9
#define SPECTRAL_TYPE_ANKH          10
#define SPECTRAL_TYPE_DEJA_VU       11
#define SPECTRAL_TYPE_HEX           12
#define SPECTRAL_TYPE_TRANCE        13
#define SPECTRAL_TYPE_MEDIUM        14
#define SPECTRAL_TYPE_CRYPTID       15
#define SPECTRAL_TYPE_SOUL          16  // hidden: only via the 0.3% soul roll
#define SPECTRAL_TYPE_BLACK_HOLE    17  // hidden: only via the 0.3% soul roll

#define SPECTRAL_TYPE_COUNT         18
#define SPECTRAL_TYPE_POOL_COUNT    16  // regular pool excludes the two hidden ones

#define HINT_SPECTRAL_TYPE_LENGTH   4

struct SpectralType
{
    uint8_t type;
    const char *name;
    int u, v;
    const char *hint_lines[HINT_SPECTRAL_TYPE_LENGTH];
};

extern struct SpectralType g_spectral_types[SPECTRAL_TYPE_COUNT];

struct Spectral
{
    struct DrawObject draw;
    uint8_t type;
    int edition;
    int sell_bonus;
};

#define BOOSTER_PACK_TYPE_STANDARD  0
#define BOOSTER_PACK_TYPE_ARCANA    1
#define BOOSTER_PACK_TYPE_CELESTIAL 2
#define BOOSTER_PACK_TYPE_BUFFOON   3
#define BOOSTER_PACK_TYPE_SPECTRAL  4

#define BOOSTER_PACK_TYPE_COUNT     5

#define BOOSTER_PACK_SIZE_NORMAL    0
#define BOOSTER_PACK_SIZE_JUMBO     1
#define BOOSTER_PACK_SIZE_MEGA      2

#define BOOSTER_PACK_SIZE_COUNT     3

#define HINT_BOOSTER_TYPE_LENGTH    3

struct BoosterPack
{
    struct DrawObject draw;
    int type;
    int size;
    int image;
};

struct BoosterPackType
{
    int type;
    int size;
    int image;
    int u, v;
    const char *name;
    const char *hint_lines[HINT_TAROT_TYPE_LENGTH];
};

#define BOOSTER_PACK_MAX_IMAGES 4

extern struct BoosterPackType g_booster_types[BOOSTER_PACK_TYPE_COUNT][BOOSTER_PACK_SIZE_COUNT][BOOSTER_PACK_MAX_IMAGES];
extern double g_booster_packs_weights[BOOSTER_PACK_TYPE_COUNT][BOOSTER_PACK_SIZE_COUNT];
extern double g_booster_packs_weights_total;

#define GAME_STAGE_BLINDS   0
#define GAME_STAGE_INGAME   1
#define GAME_STAGE_SHOP     2

#define GAME_SUBSTAGE_BLINDS_DEFAULT        0

#define GAME_SUBSTAGE_INGAME_PICK_HAND      0
#define GAME_SUBSTAGE_INGAME_WON            1
#define GAME_SUBSTAGE_INGAME_WON_END        2
#define GAME_SUBSTAGE_INGAME_LOST_END       3

#define GAME_SUBSTAGE_SHOP_MAIN             0
#define GAME_SUBSTAGE_SHOP_BOOSTER_HAND     1
#define GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND  2

#define GAME_SUBSTAGE_DECK_INFO             4
#define GAME_SUBSTAGE_RUN_INFO              5

#define GAME_POKER_HAND_NONE            0
#define GAME_POKER_HAND_HIGH_CARD       1
#define GAME_POKER_HAND_PAIR            2
#define GAME_POKER_HAND_TWO_PAIR        3
#define GAME_POKER_HAND_THREE_OF_A_KIND 4
#define GAME_POKER_HAND_STRAIGHT        5
#define GAME_POKER_HAND_FLUSH           6
#define GAME_POKER_HAND_FULL_HOUSE      7
#define GAME_POKER_HAND_FOUR_OF_A_KIND  8
#define GAME_POKER_HAND_STRAIGHT_FLUSH   9
#define GAME_POKER_HAND_FIVE_OF_A_KIND   10
#define GAME_POKER_HAND_FLUSH_HOUSE      11
#define GAME_POKER_HAND_FLUSH_FIVE       12

#define GAME_POKER_HAND_COUNT           13

extern char *g_poker_hand_names[GAME_POKER_HAND_COUNT];

#define GAME_BLIND_SMALL            0
#define GAME_BLIND_LARGE            1
#define GAME_BLIND_OX               2
#define GAME_BLIND_HOOK             3
#define GAME_BLIND_MOUTH            4
#define GAME_BLIND_FISH             5
#define GAME_BLIND_CLUB             6
#define GAME_BLIND_MANACLE          7
#define GAME_BLIND_TOOTH            8
#define GAME_BLIND_WALL             9
#define GAME_BLIND_HOUSE            10
#define GAME_BLIND_MARK             11
#define GAME_BLIND_CERULEAN_BELL    12
#define GAME_BLIND_WHEEL           13
#define GAME_BLIND_ARM             14
#define GAME_BLIND_PSYCHIC         15
#define GAME_BLIND_GOAD            16
#define GAME_BLIND_WATER           17
#define GAME_BLIND_EYE             18
#define GAME_BLIND_PLANT           19
#define GAME_BLIND_NEEDLE           20
#define GAME_BLIND_HEAD            21
#define GAME_BLIND_VERDANT_LEAF     22
#define GAME_BLIND_VIOLET_VESSEL   23
#define GAME_BLIND_WINDOW          24
#define GAME_BLIND_SERPENT         25
#define GAME_BLIND_PILLAR          26
#define GAME_BLIND_FLINT           27
#define GAME_BLIND_AMBER_ACORN     28
#define GAME_BLIND_CRIMSON_HEART   29
#define GAME_BLIND_TYPE_COUNT       30

struct Blind
{
    struct DrawObject draw;
    int type;
    int size;
    int image;
};

struct BlindType
{
    int type;
    const char *name;
    const char *description[2];
    int cash_out_blind;
    float mult;
    bool boss;
    bool showdown;
    int min, max;
    uint32_t color;
    int u, v;
};

extern struct BlindType g_blind_types[GAME_BLIND_TYPE_COUNT];

#define SCORE_NUMBER_ADD_CHIPS  0
#define SCORE_NUMBER_ADD_MULT   1
#define SCORE_NUMBER_MULT_MULT  2
#define SCORE_NUMBER_ADD_MONEY  3
#define SCORE_NUMBER_AGAIN      4
#define SCORE_POPUP_COUNT       4   // ring of simultaneous popups

#define MAX_ITEM_TYPES  20

enum ItemLocation
{
    ITEM_LOCATION_TOP,
    ITEM_LOCATION_CONSUMABLE,
    ITEM_LOCATION_HAND,
    ITEM_LOCATION_SHOP_SINGLES
};

enum ItemType
{
    ITEM_TYPE_JOKER,
    ITEM_TYPE_CARD,
    ITEM_TYPE_TAROT,
    ITEM_TYPE_PLANET,
    ITEM_TYPE_SPECTRAL
};

#define MAX_CONSUMABLES 100

struct Consumables
{
    struct ConsumableItem {
        enum ItemType type;
        struct Planet planet;
        struct Tarot tarot;
        struct Spectral spectral;
    } items[MAX_CONSUMABLES];
    int item_count;
};

#define MAX_BOOSTERS    30
#define MAX_SHOP_VOUCHERS 8
#define VOUCHER_TYPE_COUNT 32
#define TAG_TYPE_COUNT 24
#define DECK_TYPE_COUNT 15
#define STAKE_COUNT 8
#define MAX_ACTIVE_TAGS 32
#define MAX_PENDING_TAG_PACKS 16

struct ShopVoucher
{
    bool available;
    int type;
    struct DrawObject draw;
};

struct ActiveTag
{
    int type;
    int orbital_hand; // only used for TAG_ORBITAL
};

struct PendingBooster
{
    int type;
    int size;
};

struct Item
{
    bool available;
    bool free_override;
    enum ItemType type;
    union
    {
        struct Joker joker;
        struct Card card;
        struct Planet planet;
        struct Tarot tarot;
        struct Spectral spectral;
    } info;
};

struct BlindState
{
    bool disabled;
    bool triggered;
    bool prepped;
    uint32_t eye_hands_played_mask;
    int mouth_only_hand;
    int ox_most_played_hand;
    int discards_sub;
    int hands_sub;
    bool manacle_active;
    double chip_target_mult;
    bool boss_used[GAME_BLIND_TYPE_COUNT];
};

struct GameState
{
    struct Jokers jokers;
    struct Consumables consumables;
    struct Cards all_cards;
    struct CardReferences full_deck;
    struct CardReferences current_deck;
    struct CardReferences hand, played_hand;
    int base_hand_size;
    int run_hand_size_modifier;   // Ouija/Ectoplasm, cumulative for the run
    int ectoplasm_uses;           // vanilla ecto_minus - 1: n-th Ectoplasm costs n hand size
    int ante, blind, round, total_hands, total_discards;
    int wealth;
    int joker_slots;
    int consumable_slots;
    int ante_score_scaling;

    int poker_hand_base_chips[GAME_POKER_HAND_COUNT];
    int poker_hand_base_mult[GAME_POKER_HAND_COUNT];
    int poker_hand_level[GAME_POKER_HAND_COUNT];

    // input
    enum
    {
        INPUT_FOCUSED_ZONE_NONE           ,
        INPUT_FOCUSED_ZONE_HAND           ,
        INPUT_FOCUSED_ZONE_JOKERS         ,
        INPUT_FOCUSED_ZONE_CONSUMABLES    ,
        INPUT_FOCUSED_ZONE_SHOP_SINGLES   ,
        INPUT_FOCUSED_ZONE_SHOP_BOOSTERS  ,
        INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND,
        INPUT_FOCUSED_ZONE_SHOP_REROLL    ,
        INPUT_FOCUSED_ZONE_BLIND          ,
        INPUT_FOCUSED_ZONE_CASH_OUT_PANEL ,
        INPUT_FOCUSED_ZONE_SORT_HAND_RANK ,
        INPUT_FOCUSED_ZONE_SORT_HAND_SUIT ,
        INPUT_FOCUSED_ZONE_HAND_PLAY      ,
        INPUT_FOCUSED_ZONE_HAND_DISCARD   ,
        INPUT_FOCUSED_ZONE_BOOSTER_ITEMS  ,
        INPUT_FOCUSED_ZONE_YOU_WIN_PANEL  ,
        INPUT_FOCUSED_ZONE_GAME_OVER_PANEL,
        INPUT_FOCUSED_ZONE_DECK           ,
        INPUT_FOCUSED_ZONE_DECK_INFO_CLOSE,
        INPUT_FOCUSED_ZONE_DECK_INFO_CARD ,
        INPUT_FOCUSED_ZONE_RUN_INFO_CLOSE ,
        INPUT_FOCUSED_ZONE_RUN_INFO       ,
        INPUT_FOCUSED_ZONE_SHOP_VOUCHERS  ,
    } input_focused_zone, previous_input_focused_zone;

    // ingame
    double score;
    int current_hands, current_discards;
    struct BlindType current_blinds[3];
    int stage, sub_stage;
    int previous_stage, previous_sub_stage;
    int selected_cards_count;
    int current_poker_hand;
    int scoring_card_count;
    double current_base_chips, current_base_mult;
    enum
    {
        SORT_CRITERIA_RANK,
        SORT_CRITERIA_SUIT
    } sort_criteria;

    int highlighted_item;

    // ingame - cash out
    int cash_out_value;
    int cash_out_blind;
    int cash_out_hands;
    int cash_out_discards;
    int cash_out_interest;
    int cash_out_jokers;
    bool cash_out_done;

    int hands_played_in_round;
    int discards_used_in_round;
    int poker_hands_played_this_round[GAME_POKER_HAND_COUNT];
    int double_tags;
    bool first_hand_drawn;
    struct BlindState blind_state;

    // vouchers
    bool vouchers_owned[VOUCHER_TYPE_COUNT];
    int current_ante_voucher;
    bool boss_rerolled_this_ante;

    // tags & skips
    struct ActiveTag blind_tags[2]; // 0 = Small Blind, 1 = Big Blind
    struct ActiveTag active_tags[MAX_ACTIVE_TAGS];
    int active_tag_count;
    int skips;
    int temp_hand_size_bonus;       // Juggle Tag: cleared at end of round
    bool shop_d6_active;            // D6 Tag: base reroll is $0 for current shop
    struct PendingBooster pending_tag_packs[MAX_PENDING_TAG_PACKS];
    int pending_tag_pack_count;
    bool in_tag_pack;
    int cash_out_tags;

    // decks & stakes
    int selected_deck;
    int selected_stake;
    int challenge;                  // -1 = none, else index into g_challenges (core/challenges.h)
    int inflation;                  // Inflation challenge: +1 to every shop price per buy / pack open (saved in the ext live byte, cap 127)
    bool endless;                   // You Win panel answered with Endless Mode
    uint8_t joker_pool_flags;       // bit 0: gros_michel_extinct, mirrored from g_joker_types[CAVENDISH].enabled (game.c packs/unpacks)

    struct
    {
        int total_items;
        int total_boosters;
        int rerolls;
        int reroll_cost;
        struct Item items[MAX_ITEM_TYPES];
        int item_count;
        struct
        {
            bool available;
            bool free_override;
            struct BoosterPack booster;
        } boosters[MAX_BOOSTERS];
        int booster_count;
        struct
        {
            int type;
            int size;
        } opened_booster;
        struct Item booster_items[MAX_ITEM_TYPES];
        int booster_item_count;
        int booster_total_items;
        struct ShopVoucher vouchers[MAX_SHOP_VOUCHERS];
        int voucher_count;
        int total_vouchers;
    } shop;

    // graphics
    struct
    {
        bool show_score_number;
        int score_number_type;
        char text[32];
        struct Card *card;
        struct Joker *joker;
        bool fixed;     // joker popups copy their position (the joker may be removed)
        float x, y;
        double text_scale;
        double back_quad_scale;
        double back_quad_angle;
    } score_number[SCORE_POPUP_COUNT];

    bool show_highlighted_card;
    float cash_out_panel_y;

    bool moving_card;
    int reorder_zone;
    int reorder_origin;
    bool cross_pressed;

    int last_used_consumable_item_type;
    int last_used_consumable_tarot_planet_type;
    int tarots_used;

    struct
    {
        int cards_played;
        int cards_discarded;
        double max_score;
        int poker_hands_played[GAME_POKER_HAND_COUNT];
        int most_played_poker_hand;
        int cards_purchased;
        int times_rerolled;
        int hands_played_total;
        int unused_discards_total;
    } stats;


    bool flush_five_enabled;
    bool flush_house_enabled;
    bool five_of_a_kind_enabled;

    bool snapshot_live;             // save marker (core/save.c): taken mid-stage, resume in place instead of re-running the stage set-up

    struct
    {
        struct Card *cards[4][MAX_CARDS];
        struct DrawObject draw[4][MAX_CARDS];
        bool in_current_deck[4][MAX_CARDS];
        int card_count[4];

        int rank_count[CARD_RANK_COUNT];
        int suit_count[4];
        int effective_rank_count[CARD_RANK_COUNT];
        int effective_suit_count[4];

        int face_count;
        int number_count;
        int effective_face_count;
        int effective_number_count;

        bool partial;
        bool effective;

        int current_card_x, current_card_y;
        struct Card current_card;
    } deck_info;

};

extern struct GameState g_game_state;
