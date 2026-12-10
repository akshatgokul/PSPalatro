"""Generate src/core/challenges.c/.h from balatro_src/challenges.lua (1.0.0n) + 1.0.1f bans.

Usage: python tools/gen_challenges.py   ($BALATRO_SRC overrides the Lua location)
Every Lua id is resolved to a macro that must already exist in src/core/*.h; unknown ids abort.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from lua_tables import find_table  # noqa: E402

ROOT = os.path.dirname(HERE)
CORE = os.path.join(ROOT, "src", "core")
LUA = os.environ.get("BALATRO_SRC") or os.path.normpath(os.path.join(ROOT, "..", "..", "..", "balatro_src"))
if not os.path.isdir(LUA):
    LUA = "S:/D-drive-backup/Self-Study/DSA-Programming/psp-balatro/balatro_src"

# 1.0.1f (operator decision 2026-12-10): bans added by the patch, https://balatrowiki.org/w/Update_1.0.1f
PATCH_101F_BANS = {
    "c_jokerless_1": ["bl_final_heart", "bl_final_leaf", "bl_final_acorn", "tag_top_up", "v_antimatter"],
    "c_typecast_1": ["bl_final_leaf"],
    "c_non_perishable_1": ["bl_final_leaf"],
    "c_mad_world_1": ["bl_plant"],
}

# Lua key -> C macro suffix where the plain upper-case suffix is not the C name.
ALIAS = {
    "j_golden": "GOLDEN_JOKER", "j_ceremonial": "CEREMONIAL_DAGGER", "j_business": "BUSINESS_CARD",
    "j_selzer": "SELTZER", "j_invisible": "INVISIBLE_JOKER", "j_marble": "MARBLE_JOKER",
    "j_oops": "OOPS_ALL_6S", "c_heirophant": "HIEROPHANT", "tag_holo": "HOLOGRAPHIC",
    "bl_final_heart": "CRIMSON_HEART", "bl_final_leaf": "VERDANT_LEAF", "bl_final_acorn": "AMBER_ACORN",
}
SUIT = {"H": "CARD_SUIT_HEARTS", "C": "CARD_SUIT_CLUBS", "D": "CARD_SUIT_DIAMONDS", "S": "CARD_SUIT_SPADES"}
RANK = {"2": "2", "3": "3", "4": "4", "5": "5", "6": "6", "7": "7", "8": "8", "9": "9",
        "T": "10", "J": "JACK", "Q": "QUEEN", "K": "KING", "A": "ACE"}
EDITION = {"foil": "FOIL", "holo": "HOLOGRAPHIC", "polychrome": "POLYCHROME", "negative": "NEGATIVE"}
SLOT = {"Small": 0, "Big": 1, "Boss": 2}
MODIFIERS = ["dollars", "hands", "discards", "hand_size", "joker_slots", "consumable_slots", "reroll_cost"]
FLAGS = ["no_extra_hand_money", "no_interest", "no_shop_jokers", "chips_dollar_cap", "all_eternal",
         "debuff_played_cards", "inflation"]
VALUES = {"flipped_cards": "flipped_cards", "minus_hand_size_per_X_dollar": "minus_hand_size_per_x_dollar",
          "set_eternal_ante": "set_eternal_ante", "set_joker_slots_ante": "set_joker_slots_ante",
          "discard_cost": "discard_cost"}

MACROS = set()
for f in os.listdir(CORE):
    if f.endswith(".h") and f != "challenges.h":
        MACROS.update(re.findall(r"#define\s+([A-Z][A-Z0-9_]+)", open(os.path.join(CORE, f)).read()))


def macro(prefix, key, strip):
    name = prefix + ALIAS.get(key, key[len(strip):].upper())
    if name not in MACROS:
        sys.exit("gen_challenges: no macro %s for %r" % (name, key))
    return name


def ban(key):
    if key.startswith("j_"):
        return "CH_BAN_JOKER", macro("JOKER_TYPE_", key, "j_")
    if key.startswith("c_"):
        t = "TAROT_TYPE_" + ALIAS.get(key, key[2:].upper())
        return ("CH_BAN_TAROT", t) if t in MACROS else ("CH_BAN_SPECTRAL", macro("SPECTRAL_TYPE_", key, "c_"))
    if key.startswith("v_"):
        return "CH_BAN_VOUCHER", macro("VOUCHER_", key, "v_")
    if key.startswith("p_"):   # the Lua entry also lists every size via ids={...}: ban the whole pack type
        return "CH_BAN_BOOSTER", macro("BOOSTER_PACK_TYPE_", key.split("_")[1], "")
    if key.startswith("tag_"):
        return "CH_BAN_TAG", macro("TAG_", key, "tag_")
    if key.startswith("bl_"):
        return "CH_BAN_BLIND", macro("GAME_BLIND_", key, "bl_")
    sys.exit("gen_challenges: unknown ban %r" % key)


def arr(t, k):
    return (t.get(k) or {}).get("_arr", [])


def gen():
    # find_table counts braces inside the commented-out TEST challenge, so drop block comments first
    text = re.sub(r"--\[\[.*?\]\]--", "", open(os.path.join(LUA, "challenges.lua"), encoding="utf-8").read(), flags=re.S)
    chs = find_table(text, r"G\.CHALLENGES\s*=\s*\{")["_arr"]
    lua_count = len(re.findall(r"^\s{8}id = 'c_", text, re.M))
    assert len(chs) == lua_count == 20, (len(chs), lua_count)

    data, recs = [], []
    for n, ch in enumerate(chs):
        cid, rules = ch["id"], ch.get("rules", {})
        f = {"no_reward": "false", "no_reward_mask": 0, "set_seed": "NULL"}
        f.update({k: "false" for k in FLAGS})
        f.update({v: 0 for v in VALUES.values()})
        f.update({k: "CH_UNSET" for k in MODIFIERS})
        for r in arr(rules, "custom"):
            k = r["id"]
            if k == "no_reward":
                f["no_reward"] = "true"
            elif k == "no_reward_specific":
                f["no_reward_mask"] |= 1 << SLOT[r["value"]]
            elif k == "set_seed":
                f["set_seed"] = '"%s"' % r["value"]
            elif k in FLAGS:
                f[k] = "true"
            elif k in VALUES:
                f[VALUES[k]] = r["value"]
            else:
                sys.exit("gen_challenges: unknown custom rule %r in %s" % (k, cid))
        for r in arr(rules, "modifiers"):
            assert r["id"] in MODIFIERS, r
            f[r["id"]] = r["value"]

        def table(ctype, suffix, rows):
            if not rows:
                return "NULL", 0
            name = "s_%s_%s" % (cid, suffix)
            data.append("static const struct %s %s[] = {\n%s\n};\n" % (ctype, name, ",\n".join("    " + r for r in rows)))
            return name, len(rows)

        jok = table("ChallengeJoker", "jokers", [
            "{ %s, CARD_EDITION_%s, %s, %s }" % (macro("JOKER_TYPE_", j["id"], "j_"), EDITION.get(j.get("edition"), "BASE"),
                                               "true" if j.get("eternal") else "false", "true" if j.get("pinned") else "false")
            for j in arr(ch, "jokers")])
        cons = table("ChallengeConsumable", "consumables", [
            "{ CH_CONS_%s, %s }" % (ban(c["id"])[0][7:], ban(c["id"])[1]) for c in arr(ch, "consumeables")])
        vou = ("NULL", 0)
        if arr(ch, "vouchers"):
            name = "s_%s_vouchers" % cid
            vs = [macro("VOUCHER_", v["id"], "v_") for v in arr(ch, "vouchers")]
            data.append("static const uint8_t %s[] = { %s };\n" % (name, ", ".join(vs)))
            vou = (name, len(vs))
        cards = table("ChallengeCard", "cards", [
            "{ CARD_RANK_%s, %s, %s, %s }" % (RANK[c["r"]], SUIT[c["s"]],
                                             "CARD_ENHANCEMENT_" + c["e"][2:].upper() if c.get("e") else "CARD_ENHANCEMENT_NONE",
                                             "CARD_SEAL_" + c["g"].upper() if c.get("g") else "CARD_SEAL_NONE")
            for c in arr(ch.get("deck", {}), "cards")])
        res = ch.get("restrictions", {})
        keys = [b["id"] for b in arr(res, "banned_cards")] + [b["id"] for b in arr(res, "banned_tags")]
        keys += [b["id"] for b in arr(res, "banned_other")] + PATCH_101F_BANS.get(cid, [])
        bans = table("ChallengeBan", "bans", ["{ %s, %s }" % ban(k) for k in keys])

        body = ['.id = "%s"' % cid, '.name = "%s"' % ch["name"].replace('"', '\\"')]
        body += [".%s = %s" % (k, f[k]) for k in ["no_reward", "no_reward_mask", "set_seed"] + FLAGS
                 + list(VALUES.values()) + MODIFIERS]
        body += [".jokers = %s, .joker_count = %d" % jok, ".consumables = %s, .consumable_count = %d" % cons,
                 ".vouchers = %s, .voucher_count = %d" % vou, ".cards = %s, .card_count = %d" % cards,
                 ".bans = %s, .ban_count = %d" % bans]
        recs.append("    { // %d\n        %s,\n    }" % (n, ",\n        ".join(body)))

    with open(os.path.join(CORE, "challenges.h"), "w", newline="\n") as fh:
        fh.write(HEADER.replace("@COUNT@", str(len(chs))))
    with open(os.path.join(CORE, "challenges.c"), "w", newline="\n") as fh:
        fh.write(C_TOP + "\n".join(data) + "\nconst struct ChallengeDef g_challenges[CHALLENGE_COUNT] = {\n"
                 + ",\n".join(recs) + "\n};\n" + C_RULES)
    print("gen_challenges: %d challenges" % len(chs))


HEADER = """#pragma once

// core/challenges.h -- GENERATED by tools/gen_challenges.py from balatro_src/challenges.lua
// plus the 1.0.1f challenge bans. Do not edit by hand. Pure portable C99.

#include "state.h"

#define CHALLENGE_COUNT @COUNT@
#define CH_UNSET (-1)          // rules.modifiers entry absent: keep the normal starting value

// Blind slot within an ante (no_reward_specific 'Small' / 'Big' / 'Boss') = state->blind (indexes
// current_blinds[3]). Values above CH_SLOT_BOSS are treated as Boss.
#define CH_SLOT_SMALL GAME_BLIND_SMALL
#define CH_SLOT_BIG   GAME_BLIND_LARGE
#define CH_SLOT_BOSS  2

#define CH_CONS_TAROT    0
#define CH_CONS_SPECTRAL 1

#define CH_BAN_JOKER    0      // type = JOKER_TYPE_*
#define CH_BAN_TAROT    1      // type = TAROT_TYPE_*
#define CH_BAN_SPECTRAL 2      // type = SPECTRAL_TYPE_*
#define CH_BAN_VOUCHER  3      // type = VOUCHER_*
#define CH_BAN_BOOSTER  4      // type = BOOSTER_PACK_TYPE_* (all sizes)
#define CH_BAN_TAG      5      // type = TAG_*
#define CH_BAN_BLIND    6      // type = GAME_BLIND_* (1.0.1f)

struct ChallengeJoker { uint8_t type, edition; bool eternal, pinned; };   // pinned: leftmost, immovable
struct ChallengeConsumable { uint8_t kind, type; };
struct ChallengeCard { uint8_t rank, suit, enhancement, seal; };
struct ChallengeBan { uint8_t kind, type; };

struct ChallengeDef
{
    const char *id;
    const char *name;

    // rules.custom
    bool no_reward;
    uint8_t no_reward_mask;    // no_reward_specific: bit (1 << CH_SLOT_*)
    const char *set_seed;      // NULL: random seed
    bool no_extra_hand_money, no_interest, no_shop_jokers;
    bool chips_dollar_cap, all_eternal, debuff_played_cards, inflation;
    int flipped_cards, minus_hand_size_per_x_dollar, set_eternal_ante, set_joker_slots_ante, discard_cost; // 0 = off

    // rules.modifiers (absolute starting values, CH_UNSET = keep)
    int dollars, hands, discards, hand_size, joker_slots, consumable_slots, reroll_cost;

    const struct ChallengeJoker *jokers;           int joker_count;
    const struct ChallengeConsumable *consumables; int consumable_count;
    const uint8_t *vouchers;                       int voucher_count;   // VOUCHER_*, owned from the start
    const struct ChallengeCard *cards;             int card_count;      // NULL: standard 52
    const struct ChallengeBan *bans;               int ban_count;
};

extern const struct ChallengeDef g_challenges[CHALLENGE_COUNT];

// Rule engine. Every function accepts c == NULL (no challenge) and then returns the normal value.
bool challenge_no_reward(const struct ChallengeDef *c, int slot);            // no_reward
bool challenge_no_reward_specific(const struct ChallengeDef *c, int slot);   // no_reward_specific
int  challenge_blind_reward(const struct ChallengeDef *c, int slot, int base_dollars);
int  challenge_money_per_hand(const struct ChallengeDef *c, int base);       // no_extra_hand_money
bool challenge_interest_enabled(const struct ChallengeDef *c, bool base);     // no_interest
bool challenge_shop_jokers_enabled(const struct ChallengeDef *c);            // no_shop_jokers (joker_rate 0)
const char *challenge_set_seed(const struct ChallengeDef *c);                // set_seed, NULL = random
int  challenge_dollars(const struct ChallengeDef *c, int base);
int  challenge_hands(const struct ChallengeDef *c, int base);
int  challenge_discards(const struct ChallengeDef *c, int base);
int  challenge_hand_size(const struct ChallengeDef *c, int base);
int  challenge_joker_slots(const struct ChallengeDef *c, int base);
int  challenge_consumable_slots(const struct ChallengeDef *c, int base);
int  challenge_reroll_cost(const struct ChallengeDef *c, int base);
bool challenge_is_banned(const struct ChallengeDef *c, int ban_kind, int type);  // banned_cards / banned_tags / 1.0.1f blinds
double challenge_cap_chips(const struct ChallengeDef *c, double chips, int dollars);  // chips_dollar_cap: min(chips, max(dollars, 0))
int  challenge_hand_size_penalty(const struct ChallengeDef *c, int dollars);   // minus_hand_size_per_X_dollar: floor(dollars / X)
bool challenge_flip_card(const struct ChallengeDef *c, double roll);           // flipped_cards N: roll in [0,1) < 1/N
bool challenge_all_eternal(const struct ChallengeDef *c);
bool challenge_debuff_played_cards(const struct ChallengeDef *c);
int  challenge_discard_cost(const struct ChallengeDef *c);                     // dollars per discard action
int  challenge_inflation_step(const struct ChallengeDef *c);                   // +1 price per buy/pack open, else 0
bool challenge_boss_makes_jokers_eternal(const struct ChallengeDef *c, int ante);   // set_eternal_ante, on beating that ante's Boss
bool challenge_boss_zeroes_joker_slots(const struct ChallengeDef *c, int ante);     // set_joker_slots_ante

// Fill state->all_cards / state->full_deck with the challenge deck (standard 52 when c->cards is NULL).
void challenge_build_full_deck(const struct ChallengeDef *c, struct GameState *state);
"""

C_TOP = """// core/challenges.c -- GENERATED by tools/gen_challenges.py. Do not edit by hand.

#include <string.h>

#include "challenges.h"
#include "tags.h"
#include "vouchers.h"

"""

C_RULES = """
bool challenge_no_reward(const struct ChallengeDef *c, int slot) { (void)slot; return c && c->no_reward; }
bool challenge_no_reward_specific(const struct ChallengeDef *c, int slot)
{
    if (slot > CH_SLOT_BOSS) slot = CH_SLOT_BOSS;
    return c && slot >= 0 && (c->no_reward_mask >> slot & 1);
}
int challenge_blind_reward(const struct ChallengeDef *c, int slot, int base_dollars)
{
    return challenge_no_reward(c, slot) || challenge_no_reward_specific(c, slot) ? 0 : base_dollars;
}
int challenge_money_per_hand(const struct ChallengeDef *c, int base) { return c && c->no_extra_hand_money ? 0 : base; }
bool challenge_interest_enabled(const struct ChallengeDef *c, bool base) { return base && !(c && c->no_interest); }
bool challenge_shop_jokers_enabled(const struct ChallengeDef *c) { return !(c && c->no_shop_jokers); }
const char *challenge_set_seed(const struct ChallengeDef *c) { return c ? c->set_seed : NULL; }

#define CH_MOD(field) (c && c->field != CH_UNSET ? c->field : base)
int challenge_dollars(const struct ChallengeDef *c, int base) { return CH_MOD(dollars); }
int challenge_hands(const struct ChallengeDef *c, int base) { return CH_MOD(hands); }
int challenge_discards(const struct ChallengeDef *c, int base) { return CH_MOD(discards); }
int challenge_hand_size(const struct ChallengeDef *c, int base) { return CH_MOD(hand_size); }
int challenge_joker_slots(const struct ChallengeDef *c, int base) { return CH_MOD(joker_slots); }
int challenge_consumable_slots(const struct ChallengeDef *c, int base) { return CH_MOD(consumable_slots); }
int challenge_reroll_cost(const struct ChallengeDef *c, int base) { return CH_MOD(reroll_cost); }
#undef CH_MOD

bool challenge_is_banned(const struct ChallengeDef *c, int ban_kind, int type)
{
    for (int i = 0; c && i < c->ban_count; i++)
        if (c->bans[i].kind == ban_kind && c->bans[i].type == type)
            return true;
    return false;
}

double challenge_cap_chips(const struct ChallengeDef *c, double chips, int dollars)
{
    double cap = dollars > 0 ? dollars : 0;
    return c && c->chips_dollar_cap && chips > cap ? cap : chips;
}
int challenge_hand_size_penalty(const struct ChallengeDef *c, int dollars)
{
    return c && c->minus_hand_size_per_x_dollar > 0 && dollars > 0 ? dollars / c->minus_hand_size_per_x_dollar : 0;
}
bool challenge_flip_card(const struct ChallengeDef *c, double roll) { return c && c->flipped_cards > 0 && roll < 1.0 / c->flipped_cards; }
bool challenge_all_eternal(const struct ChallengeDef *c) { return c && c->all_eternal; }
bool challenge_debuff_played_cards(const struct ChallengeDef *c) { return c && c->debuff_played_cards; }
int challenge_discard_cost(const struct ChallengeDef *c) { return c ? c->discard_cost : 0; }
int challenge_inflation_step(const struct ChallengeDef *c) { return c && c->inflation ? 1 : 0; }
bool challenge_boss_makes_jokers_eternal(const struct ChallengeDef *c, int ante) { return c && c->set_eternal_ante > 0 && c->set_eternal_ante == ante; }
bool challenge_boss_zeroes_joker_slots(const struct ChallengeDef *c, int ante) { return c && c->set_joker_slots_ante > 0 && c->set_joker_slots_ante == ante; }

void challenge_build_full_deck(const struct ChallengeDef *c, struct GameState *state)
{
    int n = c && c->cards ? c->card_count : 52;
    for (int i = 0; i < n; i++)
    {
        struct Card *card = &state->all_cards.cards[i];
        memset(card, 0, sizeof(*card));
        if (c && c->cards)
        {
            card->rank = c->cards[i].rank;
            card->suit = c->cards[i].suit;
            card->enhancement = c->cards[i].enhancement;
            card->seal = c->cards[i].seal;
        }
        else
        {
            card->rank = (uint8_t)(i % CARD_RANK_COUNT);
            card->suit = (uint8_t)(i / CARD_RANK_COUNT);
        }
        card->edition = CARD_EDITION_BASE;
        card->draw.alpha = 1.0f;
        card->draw.scale = 1.0f;
        state->full_deck.cards[i] = card;
    }
    state->all_cards.card_count = (uint16_t)n;
    state->full_deck.card_count = (uint16_t)n;
}
"""

if __name__ == "__main__":
    gen()
