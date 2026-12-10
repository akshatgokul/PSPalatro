#!/usr/bin/env python3
"""Data, localization, and numeric audit: the port's C tables against vanilla Lua.

Compares, for every joker, tarot, planet, spectral, voucher, tag, deck, stake,
blind, booster pack, enhancement, edition, and seal:
  1. Structural data: cost / rarity / values / sprite position / Blueprint compat /
     scoring constants in automated_events.c.
  2. Localization pass (en-us.lua): exact display names and placeholder-substituted
     descriptions (#1#, #2#, ... substituted from game.lua config using the exact
     loc_vars rules from card.lua, common_events.lua, back.lua, tag.lua, blind.lua,
     with {C:..} formatting tags stripped).
  3. Numeric golden checks:
     - Planet level-up chips/mult in BOTH g_planet_types (src/game.c) and
       tag_level_up_poker_hand (src/core/tags.c) against game.lua hands + cross-check.
     - Blind base chip amounts per ante for scaling 1/2/3 (src/core/stakes.c) and
       endless formula constants against misc_functions.lua get_blind_amount.
     - Voucher numeric effects (src/core/vouchers.c, vouchers.h, automated_events.c)
       against game.lua P_CENTERS & init_game_object().
     - Shop item weights/rates, booster pack weights, and tag numeric constants
       against game.lua.

Deliberate / v1.0.1o / tracked differences live in tools/audit_whitelist.txt.
Exit status 1 when any unexplained difference remains.

Usage: python -I tools/audit_data.py [-v]       (-v also lists the whitelisted rows)
Spec location: $BALATRO_SRC or <repo>/../../../balatro_src
"""
import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from lua_tables import find_table  # noqa: E402

ROOT = os.path.dirname(HERE)
SRC = os.path.join(ROOT, "src")
WHITELIST_PATH = os.path.join(HERE, "audit_whitelist.txt")
LUA = os.environ.get("BALATRO_SRC") or os.path.normpath(os.path.join(ROOT, "..", "..", "..", "balatro_src"))
if not os.path.isdir(LUA):
    LUA = "S:/D-drive-backup/Self-Study/DSA-Programming/psp-balatro/balatro_src"


def read(path):
    with open(path, encoding="utf8", errors="replace") as f:
        return f.read()


# --------------------------------------------------------------------------
# whitelist: loaded from tools/audit_whitelist.txt
# (kind, item name, field) -> (category, reason)
# --------------------------------------------------------------------------
WHITELIST = {}


def load_whitelist():
    WHITELIST.clear()
    for lineno, raw in enumerate(read(WHITELIST_PATH).splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        parts = [p.strip() for p in line.split(" | ")]
        if len(parts) != 5:
            raise SystemExit("audit_whitelist.txt:%d: expected 5 ' | '-separated fields" % lineno)
        kind, names, field, category, reason = parts
        if category not in ("version-drift", "deliberate", "port-bug-known"):
            raise SystemExit("audit_whitelist.txt:%d: unknown category %r" % (lineno, category))
        for n in names.split("|"):
            WHITELIST[(kind, n.strip(), field)] = (category, reason)


def lookup_whitelist(kind, item, field):
    return WHITELIST.get((kind, item, field)) or WHITELIST.get((kind, item, "*"))


# --------------------------------------------------------------------------
# C table reader
# --------------------------------------------------------------------------
DEFINES = {}


def load_defines():
    pat = re.compile(r"^\s*#define\s+([A-Za-z_]\w*)\s+(.+?)\s*(?://.*)?$", re.M)
    files = glob.glob(os.path.join(SRC, "core", "*.h")) + [os.path.join(SRC, "global.h")]
    raw = {}
    for f in files:
        for m in pat.finditer(read(f)):
            raw[m.group(1)] = m.group(2).strip()

    def ev(name, depth=0):
        v = raw.get(name)
        if v is None or depth > 8:
            return None
        v = v.strip("() ")
        try:
            return int(v, 0)
        except ValueError:
            pass
        return ev(v, depth + 1) if re.fullmatch(r"[A-Za-z_]\w*", v) else None

    for k in raw:
        r = ev(k)
        if r is not None:
            DEFINES[k] = r


def strip_comments(s):
    out, i, n = [], 0, len(s)
    while i < n:
        c = s[i]
        if c == '"':
            j = i + 1
            while s[j] != '"':
                j += 2 if s[j] == "\\" else 1
            out.append(s[i:j + 1])
            i = j + 1
        elif s.startswith("//", i):
            while i < n and s[i] != "\n":
                i += 1
        elif s.startswith("/*", i):
            i = s.index("*/", i) + 2
        else:
            out.append(c)
            i += 1
    return "".join(out)


def c_scalar(tok):
    tok = tok.strip()
    if tok == "NULL":
        return None
    if tok in ("true", "false"):
        return tok == "true"
    if re.fullmatch(r"-?\d+", tok) or re.fullmatch(r"0[xX][0-9a-fA-F]+u?", tok):
        return int(tok.rstrip("uU"), 0)
    if re.fullmatch(r"-?\d+(\.\d+)?f?", tok):
        return float(tok.rstrip("f"))
    neg = tok.startswith("-")
    name = tok.lstrip("-")
    if name in DEFINES:
        return -DEFINES[name] if neg else DEFINES[name]
    return tok


def parse_init(s, i):
    """Parse one initializer element at s[i]; returns (value, next_index)."""
    while s[i] in " \t\r\n":
        i += 1
    if s[i] == "{":
        i += 1
        items = []
        while True:
            while s[i] in " \t\r\n,":
                i += 1
            if s[i] == "}":
                return items, i + 1
            v, i = parse_init(s, i)
            items.append(v)
    if s[i] == '"':
        parts = []
        while s[i] == '"':
            j = i + 1
            buf = []
            while s[j] != '"':
                if s[j] == "\\":
                    j += 1
                    buf.append({"n": "\n", "t": "\t"}.get(s[j], s[j]))
                else:
                    buf.append(s[j])
                j += 1
            parts.append("".join(buf))
            i = j + 1
            while s[i] in " \t\r\n":
                i += 1
        return "".join(parts), i
    j = i
    while s[j] not in ",}":
        j += 1
    return c_scalar(s[i:j]), j


def c_table(path, decl_regex):
    text = strip_comments(read(os.path.join(SRC, path)))
    m = re.search(decl_regex + r"\s*(?:\[[^\]]*\]\s*)*=\s*\{", text)
    if not m:
        raise SystemExit("audit: table not found: " + decl_regex)
    v, _ = parse_init(text, m.end() - 1)
    return v


def c_func_body(src, fn_name):
    m = re.search(r"\b" + fn_name + r"\s*\([^)]*\)\s*\{(.*?)\n\}", src, re.S)
    if not m:
        raise SystemExit("audit: function not found: " + fn_name)
    return m.group(1)


# --------------------------------------------------------------------------
# text normalisation & exact placeholder substitution (#1#, #2#, ...)
# --------------------------------------------------------------------------
ARTICLES = re.compile(r" (the|a|an) ")
DYN = "<DYN>"


def fmt_num(x):
    if isinstance(x, float) and x.is_integer():
        return str(int(x))
    return str(x)


def squash(s):
    return re.sub(r"[^a-z0-9.$+-]", "", ARTICLES.sub(" ", s.lower()))


def strip_c_markup(lines, drop_parens=True):
    kept = []
    for l in lines:
        if not l or "Currently" in l:
            continue
        st = l.strip()
        if drop_parens and st.startswith("("):
            continue
        kept.append(l)
    s = " ".join(kept)
    # Blind The Ox uses literal '#1#' for dynamic hand name; strip before 2-char colour codes
    s = re.sub(r"#1#(?!c)", "", s)
    s = re.sub(r"#[jt]", "", s)
    s = re.sub(r"#[0-9a-g-]", "", s)
    return re.sub(r"\s+", " ", s).strip()


def sub_lua_text(lines, vars_list):
    """Substitute #1#, #2#... in en-us.lua text lines and strip {C:..} tags."""
    keep = [l for l in lines if not l.strip().startswith(("{C:inactive", "{s:0.8")) and "Currently" not in l]
    s = " ".join(keep)
    s = re.sub(r"\{[^}]*\}", "", s)

    def repl(m):
        idx = int(m.group(1)) - 1
        if 0 <= idx < len(vars_list) and vars_list[idx] is not None:
            val = vars_list[idx]
            return DYN if val == DYN else fmt_num(val)
        return m.group(0)

    s = re.sub(r"#(\d+)#", repl, s)
    return re.sub(r"\s+", " ", s).strip()


def hint_matches_sub(c_lines, lua_lines, vars_list):
    """Compare C hint lines against placeholder-substituted en-us.lua lines."""
    subbed = sub_lua_text(lua_lines, vars_list)
    out = []
    for piece in re.split(r"(<DYN>)", subbed):
        out.append(".*" if piece == DYN else re.escape(squash(piece)))
    pat = "".join(out)
    # Try dropping C parenthetical notes (like '(Must have room)') first; also allow keeping if Lua keeps '(Max of $50)'
    c_clean_drop = strip_c_markup(c_lines, drop_parens=True)
    if re.fullmatch(pat, squash(c_clean_drop)) is not None:
        return True, c_clean_drop, subbed
    c_clean_keep = strip_c_markup(c_lines, drop_parens=False)
    if re.fullmatch(pat, squash(c_clean_keep)) is not None:
        return True, c_clean_keep, subbed
    return False, c_clean_keep, subbed


# --------------------------------------------------------------------------
# Exact loc_vars rules from vanilla Lua
# --------------------------------------------------------------------------
def joker_loc_vars(k, v):
    """Exact loc_vars from balatro_src/card.lua:692-882 (using base config values)."""
    name = v["name"]
    cfg = v.get("config", {})
    ex = cfg.get("extra")
    if name == "Joker":
        return [cfg.get("mult")]
    if name in ("Jolly Joker", "Zany Joker", "Mad Joker", "Crazy Joker", "Droll Joker"):
        return [cfg.get("t_mult"), cfg.get("type")]
    if name in ("Sly Joker", "Wily Joker", "Clever Joker", "Devious Joker", "Crafty Joker"):
        return [cfg.get("t_chips"), cfg.get("type")]
    if name == "Half Joker":
        return [ex["mult"], ex["size"]]
    if name in ("Fortune Teller", "Steel Joker", "Stone Joker", "Blue Joker", "Abstract Joker", "Cloud 9", "Bull", "Satellite"):
        return [ex, DYN]
    if name in ("Chaos the Clown", "Credit Card", "Golden Joker", "Banner", "8 Ball",
                "Fibonacci", "Scary Face", "Delayed Gratification", "Even Steven", "Odd Todd",
                "Egg", "Burglar", "DNA", "Hiker", "Golden Ticket", "Acrobat", "Rough Gem",
                "Arrowhead", "Onyx Agate", "Flower Pot", "Seeing Double", "Matador",
                "Riff-raff", "Vagabond", "Baron", "Photograph", "Gift Card", "To the Moon",
                "Baseball Card", "Trading Card", "Seltzer", "Smiley Face", "Shoot the Moon",
                "Triboulet", "Perkeo"):
        return [ex]
    if name in ("Space Joker", "Business Card", "Hallucination"):
        return [1, ex]
    if name == "Drunkard":
        return [cfg.get("d_size")]
    if name == "Green Joker":
        return [ex["hand_add"], ex["discard_sub"], DYN]
    if name in ("Greedy Joker", "Lusty Joker", "Wrathful Joker", "Gluttonous Joker"):
        suit_sing = {"Diamonds": "Diamond", "Hearts": "Heart", "Spades": "Spade", "Clubs": "Club"}[ex["suit"]]
        return [ex["s_mult"], suit_sing]
    if name in ("Hack", "Dusk", "Sock and Buskin", "Hanging Chad"):
        return [ex + 1]
    if name == "Faceless Joker":
        return [ex["dollars"], ex["faces"]]
    if name == "Juggler":
        return [cfg.get("h_size")]
    if name in ("Joker Stencil", "Ceremonial Dagger", "Swashbuckler"):
        return [DYN]
    if name == "Mystic Summit":
        return [ex["mult"], ex["d_remaining"]]
    if name == "Loyalty Card":
        return [ex["Xmult"], ex["every"] + 1, DYN]
    if name == "Gros Michel":
        return [ex["mult"], 1, ex["odds"]]
    if name == "Scholar":
        return [ex["mult"], ex["chips"]]
    if name == "Spare Trousers":
        return [ex, "Two Pair", DYN]
    if name in ("Ride the Bus", "Constellation", "Throwback", "Glass Joker", "Hit the Road",
                "Red Card", "Madness", "Vampire", "Hologram", "Obelisk", "Lucky Cat",
                "Flash Card", "Campfire", "Invisible Joker", "Driver's License", "Caino"):
        return [ex, DYN]
    if name == "Blackboard":
        return [ex, "Spades", "Clubs"]
    if name in ("Runner", "Wee Joker", "Square Joker", "Ice Cream"):
        return [DYN, ex["chip_mod"]]
    if name == "To Do List":
        return [ex["dollars"], DYN]
    if name == "Troubadour":
        return [ex["h_size"], -ex["h_plays"]]
    if name == "Bloodstone":
        return [1, ex["odds"], ex["Xmult"]]
    if name == "Merry Andy":
        return [cfg.get("d_size"), cfg.get("h_size")]
    if name == "The Idol":
        return [ex, DYN, DYN]
    if name in ("The Duo", "The Trio", "The Family", "The Order", "The Tribe"):
        return [cfg.get("Xmult"), cfg.get("type")]
    if name == "Cavendish":
        return [ex["Xmult"], 1, ex["odds"]]
    if name == "Card Sharp":
        return [ex["Xmult"]]
    if name == "Seance":
        return [ex["poker_hand"]]
    if name == "Rocket":
        return [DYN, ex["increase"]]
    if name == "Turtle Bean":
        return [DYN, ex["h_mod"]]
    if name == "Erosion":
        return [ex, DYN, 52]
    if name == "Reserved Parking":
        return [ex["dollars"], 1, ex["odds"]]
    if name in ("Mail-In Rebate", "Ancient Joker"):
        return [ex, DYN]
    if name == "Diet Cola":
        return ["Double Tag"]
    if name in ("Popcorn", "Ramen"):
        return [DYN, ex]
    if name == "Walkie Talkie":
        return [ex["chips"], ex["mult"]]
    if name == "Castle":
        return [ex["chip_mod"], DYN, DYN]
    if name == "Stuntman":
        return [ex["chip_mod"], ex["h_size"]]
    if name == "Bootstraps":
        return [ex["mult"], ex["dollars"]]
    if name == "Yorick":
        return [ex["xmult"], ex["discards"], DYN]
    return []


def tarot_loc_vars(loc, k, v):
    """Exact loc_vars from balatro_src/functions/common_events.lua:2643-2677."""
    name = v["name"]
    cfg = v.get("config", {})
    if name == "The Hermit":
        return [cfg.get("extra")]
    if name == "Temperance":
        return [cfg.get("extra"), DYN]
    if name == "The Wheel of Fortune":
        return [1, cfg.get("extra")]
    if name == "The Emperor":
        return [cfg.get("tarots")]
    if name == "The High Priestess":
        return [cfg.get("planets")]
    if name == "The Fool":
        return [DYN]
    if cfg.get("mod_conv") and cfg["mod_conv"] in loc["Enhanced"]:
        return [cfg.get("max_highlighted"), loc["Enhanced"][cfg["mod_conv"]]["name"]]
    if cfg.get("suit_conv"):
        return [cfg.get("max_highlighted"), cfg["suit_conv"]]
    if cfg.get("max_highlighted"):
        return [cfg.get("max_highlighted")]
    return []


def spectral_loc_vars(k, v):
    """Exact loc_vars from balatro_src/functions/common_events.lua:2599-2633."""
    name = v["name"]
    cfg = v.get("config", {})
    ex = cfg.get("extra")
    if name in ("Familiar", "Grim", "Incantation", "Cryptid"):
        return [ex]
    if name == "Immolate":
        return [ex["destroy"], ex["dollars"]]
    if name in ("Talisman", "Deja Vu", "Trance", "Medium"):
        return [cfg.get("max_highlighted")]
    if name == "Ectoplasm":
        return [1]
    return []


def voucher_loc_vars(k, v):
    """Exact loc_vars from balatro_src/functions/common_events.lua:2530-2561."""
    name = v["name"]
    cfg = v.get("config", {})
    ex = cfg.get("extra")
    if name in ("Tarot Merchant", "Tarot Tycoon", "Planet Merchant", "Planet Tycoon"):
        return [cfg.get("extra_disp")]
    if name in ("Seed Money", "Money Tree"):
        return [ex // 5]
    if ex is not None:
        return [ex]
    return []


def back_loc_vars(loc, k, v):
    """Exact loc_vars from balatro_src/back.lua:55-74."""
    name = v["name"]
    cfg = v.get("config", {})
    if name == "Blue Deck":
        return [cfg["hands"]]
    if name == "Red Deck":
        return [cfg["discards"]]
    if name == "Yellow Deck":
        return [cfg["dollars"]]
    if name == "Green Deck":
        return [cfg["extra_hand_bonus"], cfg["extra_discard_bonus"]]
    if name == "Black Deck":
        return [cfg["joker_slot"], -cfg["hands"]]
    if name == "Magic Deck":
        return [loc["Voucher"]["v_crystal_ball"]["name"], loc["Tarot"]["c_fool"]["name"]]
    if name == "Nebula Deck":
        return [loc["Voucher"]["v_telescope"]["name"], -1]
    if name == "Ghost Deck":
        return [loc["Spectral"]["c_hex"]["name"]]
    if name == "Zodiac Deck":
        return [loc["Voucher"]["v_tarot_merchant"]["name"], loc["Voucher"]["v_planet_merchant"]["name"],
                loc["Voucher"]["v_overstock_norm"]["name"]]
    if name == "Painted Deck":
        return [cfg["hand_size"], cfg["joker_slot"]]
    if name == "Anaglyph Deck":
        return [loc["Tag"]["tag_double"]["name"]]
    if name == "Plasma Deck":
        return [cfg["ante_scaling"]]
    return []


def tag_loc_vars(k, v):
    """Exact loc_vars from balatro_src/tag.lua:533-549."""
    name = v["name"]
    cfg = v.get("config", {})
    if name == "Investment Tag":
        return [cfg["dollars"]]
    if name == "Handy Tag":
        return [cfg["dollars_per_hand"], DYN]
    if name == "Garbage Tag":
        return [cfg["dollars_per_discard"], DYN]
    if name == "Economy Tag":
        return [cfg["max"]]
    if name == "Juggle Tag":
        return [cfg["h_size"]]
    if name == "Top-up Tag":
        return [cfg["spawn_jokers"]]
    if name == "Skip Tag":
        return [cfg["skip_bonus"], DYN]
    if name == "Orbital Tag":
        return [DYN, cfg["levels"]]
    return []


def enhanced_loc_vars(k, v):
    cfg = v.get("config", {})
    if k == "m_bonus":
        return [cfg["bonus"]]
    if k == "m_mult":
        return [cfg["mult"]]
    if k == "m_glass":
        return [cfg["Xmult"], 1, cfg["extra"]]
    if k == "m_steel":
        return [cfg["h_x_mult"]]
    if k == "m_stone":
        return [cfg["bonus"]]
    if k == "m_gold":
        return [cfg["h_dollars"]]
    if k == "m_lucky":
        return [1, cfg["mult"], 5, cfg["p_dollars"], 15]
    return []


def edition_loc_vars(k, v):
    cfg = v.get("config", {})
    if "extra" in cfg:
        return [cfg["extra"]]
    return []


# --------------------------------------------------------------------------
# diff collection
# --------------------------------------------------------------------------
DIFFS = []      # (kind, item, field, c_value, lua_value, (cat, reason) or None)
CHECKED = {}


def diff(kind, item, field, cval, lval):
    CHECKED[kind] = CHECKED.get(kind, 0) + 1
    if cval == lval:
        return
    DIFFS.append((kind, item, field, cval, lval, lookup_whitelist(kind, item, field)))


def count(kind, n=1):
    CHECKED[kind] = CHECKED.get(kind, 0) + n


def lua_loc(loc, group, key):
    e = loc[group].get(key, {})
    t = e.get("text", {})
    return t.get("_arr", []) if isinstance(t, dict) else []


def lua_loc_name(loc, group, key, fallback):
    return loc[group].get(key, {}).get("name", fallback)


def norm_name(s):
    return re.sub(r"[^a-z0-9]", "", s.lower())


def pairing(kind, c_items, lua_items, c_name, lua_name, c_pos=None, lua_pos=None):
    """Pair C rows with Lua rows by name, then by sprite position. Yields (c, lua)."""
    by_name = {norm_name(lua_name(k, v)): (k, v) for k, v in lua_items}
    left = dict(lua_items)
    pairs = []
    unmatched = []
    for c in c_items:
        hit = by_name.get(norm_name(c_name(c)))
        if hit and hit[0] in left:
            pairs.append((c, hit[0]))
            del left[hit[0]]
        else:
            unmatched.append(c)
    if c_pos:
        by_pos = {lua_pos(v): k for k, v in left.items()}
        for c in unmatched[:]:
            k = by_pos.get(c_pos(c))
            if k in left:
                pairs.append((c, k))
                del left[k]
                unmatched.remove(c)
    for c in unmatched:
        diff(kind, c_name(c), "exists in Lua", c_name(c), None)
    for k in left:
        diff(kind, lua_name(k, left[k]), "exists in C", None, lua_name(k, left[k]))
    return pairs


# --------------------------------------------------------------------------
# main audit
# --------------------------------------------------------------------------
KIND_NAMES = ()


def audit():
    global KIND_NAMES
    load_whitelist()
    load_defines()
    KIND_NAMES = ["Standard", "Arcana", "Celestial", "Buffoon", "Spectral"]
    game = read(os.path.join(LUA, "game.lua"))
    misc_lua = read(os.path.join(LUA, "functions", "misc_functions.lua"))
    loc = find_table(read(os.path.join(LUA, "localization", "en-us.lua")), r"descriptions\s*=\s*\{")
    centers = find_table(game, r"self\.P_CENTERS\s*=\s*\{")
    tags = find_table(game, r"self\.P_TAGS\s*=\s*\{")
    blinds = find_table(game, r"self\.P_BLINDS\s*=\s*\{")
    stakes = find_table(game, r"self\.P_STAKES\s*=\s*\{")

    by_set = lambda s: [(k, v) for k, v in centers.items() if isinstance(v, dict) and v.get("set") == s]
    pos = lambda v: (v["pos"]["x"], v["pos"]["y"])

    def check_hint(kind, name, c_lines, lua_lines, vars_list):
        count(kind)
        ok, cs, ls = hint_matches_sub(c_lines, lua_lines, vars_list)
        if not ok:
            DIFFS.append((kind, name, "hint", cs, ls, lookup_whitelist(kind, name, "hint")))

    # ---- jokers ----
    jt = c_table("game.c", r"struct JokerType\s+g_joker_types")
    jp = pairing("joker", jt, by_set("Joker"), lambda c: c[1],
                 lambda k, v: lua_loc_name(loc, "Joker", k, v["name"]),
                 lambda c: (c[5], c[6]), lambda v: pos(v))
    for c, k in jp:
        v = centers[k]
        name = c[1]
        diff("joker", name, "name", c[1], lua_loc_name(loc, "Joker", k, v["name"]))
        diff("joker", name, "cost", c[2], v["cost"])
        diff("joker", name, "rarity", c[3] + 1, v["rarity"])
        diff("joker", name, "sprite", (c[5], c[6]), pos(v))
        diff("joker", name, "enabled", c[4], v["rarity"] != 4)
        check_hint("joker", name, [l for l in c[7] if l], lua_loc(loc, "Joker", k), joker_loc_vars(k, v))

    # ---- Blueprint compatibility list (jokers.c switch vs blueprint_compat) ----
    bp_src = read(os.path.join(SRC, "core", "jokers.c"))
    start = bp_src.index("switch (joker_type)")
    block = bp_src[start:bp_src.index("return false;", start)]
    c_incompat = {norm_name(m) for m in re.findall(r"case JOKER_TYPE_(\w+):", block)}
    sym_to_name = {}
    for m in re.finditer(r"\{\s*JOKER_TYPE_(\w+)\s*,\s*\"([^\"]+)\"", strip_comments(read(os.path.join(SRC, "game.c")))):
        sym_to_name[norm_name(m.group(1))] = m.group(2)
    lua_incompat = {norm_name(lua_loc_name(loc, "Joker", k, v["name"])) for k, v in by_set("Joker") if not v.get("blueprint_compat")}
    c_incompat_names = {norm_name(sym_to_name.get(s, s)) for s in c_incompat}
    for n in sorted(lua_incompat | c_incompat_names):
        diff("blueprint_compat", n, "incompatible", n in c_incompat_names, n in lua_incompat)

    # ---- tarots ----
    tt = c_table("game.c", r"struct TarotType\s+g_tarot_types")
    for c, k in pairing("tarot", tt, by_set("Tarot"), lambda c: c[1],
                        lambda k, v: lua_loc_name(loc, "Tarot", k, v["name"]),
                        lambda c: (c[4], c[5]), pos):
        v = centers[k]
        n = c[1]
        diff("tarot", n, "name", c[1], lua_loc_name(loc, "Tarot", k, v["name"]))
        diff("tarot", n, "sprite", (c[4], c[5]), pos(v))
        diff("tarot", n, "cost", 3, v["cost"])
        cfg = v.get("config", {})
        mx = cfg.get("max_highlighted", 0)
        mn = cfg.get("min_highlighted", mx)
        if k == "c_death":
            mn = mx = 2
        diff("tarot", n, "max_targets", c[3], mx)
        diff("tarot", n, "min_targets", c[2], mn if mx else 0)
        check_hint("tarot", n, [l for l in c[6] if l], lua_loc(loc, "Tarot", k), tarot_loc_vars(loc, k, v))

    # ---- planets (g_planet_types in game.c AND tag_level_up_poker_hand in core/tags.c) ----
    pt = c_table("game.c", r"struct PlanetType\s+g_planet_types")
    tag_chips = c_table("core/tags.c", r"static const int add_chips")
    tag_mult = c_table("core/tags.c", r"static const int add_mult")
    hand_names = {"High Card": 1, "Pair": 2, "Two Pair": 3, "Three of a Kind": 4, "Straight": 5, "Flush": 6,
                  "Full House": 7, "Four of a Kind": 8, "Straight Flush": 9, "Five of a Kind": 10,
                  "Flush House": 11, "Flush Five": 12}
    hand_lua = parse_hands(game)
    for c, k in pairing("planet", pt, by_set("Planet"), lambda c: c[1],
                        lambda k, v: lua_loc_name(loc, "Planet", k, v["name"]),
                        lambda c: (c[5], c[6]), pos):
        v = centers[k]
        n = c[1]
        hn = v["config"]["hand_type"]
        h = hand_lua[hn]
        hidx = hand_names[hn]
        diff("planet", n, "name", c[1], lua_loc_name(loc, "Planet", k, v["name"]))
        diff("planet", n, "sprite", (c[5], c[6]), pos(v))
        diff("planet", n, "hand", c[2], hidx)
        diff("planet", n, "mult/level", c[3], h["l_mult"])
        diff("planet", n, "chips/level", c[4], h["l_chips"])
        diff("planet", n, "cost", 3, v["cost"])
        # Cross-check core/tags.c tag_level_up_poker_hand against BOTH game.c and game.lua
        diff("planet_tags", n, "sync_game_c_mult", tag_mult[hidx], c[3])
        diff("planet_tags", n, "sync_game_c_chips", tag_chips[hidx], c[4])
        diff("planet_tags", n, "mult/level", tag_mult[hidx], h["l_mult"])
        diff("planet_tags", n, "chips/level", tag_chips[hidx], h["l_chips"])

    # ---- poker hand base values ----
    gsrc = read(os.path.join(SRC, "game.c"))
    for hn, idx in hand_names.items():
        sym = "GAME_POKER_HAND_" + re.sub(r"[^A-Z]+", "_", hn.upper()).strip("_")
        cm = re.search(r"poker_hand_base_chips\[%s\]\s*=\s*(\d+)" % sym, gsrc)
        mm = re.search(r"poker_hand_base_mult\[%s\]\s*=\s*(\d+)" % sym, gsrc)
        diff("hand", hn, "base chips", int(cm.group(1)) if cm else None, hand_lua[hn]["chips"])
        diff("hand", hn, "base mult", int(mm.group(1)) if mm else None, hand_lua[hn]["mult"])

    # ---- spectrals ----
    st = c_table("game.c", r"struct SpectralType\s+g_spectral_types")
    for c, k in pairing("spectral", st, by_set("Spectral"), lambda c: c[1],
                        lambda k, v: lua_loc_name(loc, "Spectral", k, v["name"]),
                        lambda c: (c[2], c[3]), pos):
        v = centers[k]
        n = c[1]
        diff("spectral", n, "name", c[1], lua_loc_name(loc, "Spectral", k, v["name"]))
        diff("spectral", n, "sprite", (c[2], c[3]), pos(v))
        check_hint("spectral", n, [l for l in c[4] if l], lua_loc(loc, "Spectral", k), spectral_loc_vars(k, v))

    # ---- vouchers ----
    vt = c_table("core/vouchers.c", r"const struct VoucherDef\s+g_voucher_defs")
    for c, k in pairing("voucher", vt, by_set("Voucher"), lambda c: c[1],
                        lambda k, v: lua_loc_name(loc, "Voucher", k, v["name"]),
                        lambda c: (c[5], c[6]), pos):
        v = centers[k]
        n = c[1]
        diff("voucher", n, "name", c[1], lua_loc_name(loc, "Voucher", k, v["name"]))
        diff("voucher", n, "cost", c[4], v["cost"])
        diff("voucher", n, "sprite", (c[5], c[6]), pos(v))
        req = v.get("requires", {}).get("_arr", [])
        c_req = vt[c[3]][1] if c[3] is not None and isinstance(c[3], int) and c[3] >= 0 else None
        l_req = lua_loc_name(loc, "Voucher", req[0], centers[req[0]]["name"]) if req else None
        diff("voucher", n, "prereq", c_req, l_req)
        check_hint("voucher", n, [l for l in c[7] if l], lua_loc(loc, "Voucher", k), voucher_loc_vars(k, v))

    # ---- tags ----
    tgt = c_table("core/tags.c", r"const struct TagDef\s+g_tag_defs")
    for c, k in pairing("tag", tgt, list(tags.items()), lambda c: c[1],
                        lambda k, v: lua_loc_name(loc, "Tag", k, v["name"]),
                        lambda c: (c[3], c[4]), pos):
        v = tags[k]
        n = c[1]
        diff("tag", n, "name", c[1], lua_loc_name(loc, "Tag", k, v["name"]))
        diff("tag", n, "min_ante", c[2], v.get("min_ante") or 1)
        diff("tag", n, "sprite", (c[3], c[4]), pos(v))
        check_hint("tag", n, [l for l in c[5] if l], lua_loc(loc, "Tag", k), tag_loc_vars(k, v))

    # ---- decks ----
    dt = c_table("core/decks.c", r"const struct DeckDef\s+g_deck_defs")
    lua_b = [(k, v) for k, v in by_set("Back") if k != "b_challenge"]
    for c, k in pairing("deck", dt, lua_b, lambda c: c[1],
                        lambda k, v: lua_loc_name(loc, "Back", k, v["name"]),
                        lambda c: (c[2], c[3]), pos):
        v = centers[k]
        n = c[1]
        diff("deck", n, "name", c[1], lua_loc_name(loc, "Back", k, v["name"]))
        diff("deck", n, "sprite", (c[2], c[3]), pos(v))
        check_hint("deck", n, [l for l in c[4] if l], lua_loc(loc, "Back", k), back_loc_vars(loc, k, v))

    # ---- stakes ----
    sk = c_table("core/stakes.c", r"const struct StakeDef\s+g_stake_defs")
    lua_stakes = list(stakes.items())
    for i, c in enumerate(sk):
        k, v = lua_stakes[i]
        n = c[1]
        diff("stake", n, "order", i + 1, v["stake_level"])
        diff("stake", n, "name", c[1], lua_loc_name(loc, "Stake", k, v["name"]))
        ll = [l for l in lua_loc(loc, "Stake", k) if "Applies all previous" not in l]
        check_hint("stake", n, [c[2]], ll, [])

    # ---- blinds ----
    bt = c_table("game.c", r"struct BlindType\s+g_blind_types")
    for c, k in pairing("blind", bt, list(blinds.items()), lambda c: c[1],
                        lambda k, v: lua_loc_name(loc, "Blind", k, v["name"]),
                        lambda c: (c[10], c[11]), pos):
        v = blinds[k]
        n = c[1]
        boss = v.get("boss")
        diff("blind", n, "name", c[1], lua_loc_name(loc, "Blind", k, v["name"]))
        diff("blind", n, "dollars", c[3], v["dollars"])
        diff("blind", n, "mult", float(c[4]), float(v["mult"]))
        diff("blind", n, "sprite", (c[10], c[11]), pos(v))
        diff("blind", n, "is_boss", c[5], bool(boss))
        if boss:
            diff("blind", n, "showdown", c[6], bool(boss.get("showdown")))
            diff("blind", n, "min_ante", c[7], boss["min"])
            diff("blind", n, "max_ante", c[8], boss["max"])
            hexcol = re.search(r"'([0-9a-fA-F]{6})'", boss_colour(v))
            if hexcol:
                rgb = int(hexcol.group(1), 16)
                bgr = 0xFF000000 | ((rgb & 0xFF) << 16) | (rgb & 0xFF00) | (rgb >> 16)
                diff("blind", n, "colour", c[9], bgr)
        ll = lua_loc(loc, "Blind", k)
        desc = [l for l in c[2] if l]
        if desc or ll:
            check_hint("blind", n, desc, ll, [DYN] if k == "bl_ox" else [])

    # ---- booster packs ----
    bp = c_table("game.c", r"struct BoosterPackType\s+g_booster_types")
    wts = c_table("game.c", r"double\s+g_booster_packs_weights")
    kind_idx = {"Standard": 0, "Arcana": 1, "Celestial": 2, "Buffoon": 3, "Spectral": 4}
    size_idx = {"normal": 0, "jumbo": 1, "mega": 2}
    lua_p = {}
    for k, v in by_set("Booster"):
        m = re.match(r"p_(\w+?)_(normal|jumbo|mega)_(\d)", k)
        lua_p[(kind_idx[v["kind"]], size_idx[m.group(2)], int(m.group(3)) - 1)] = (k, v)
    for t, sizes in enumerate(bp):
        for s, imgs in enumerate(sizes):
            lua_sum = sum(v["weight"] for (tt, ss, _), (_, v) in lua_p.items() if (tt, ss) == (t, s))
            diff("booster", "%s pack weight" % KIND_NAMES[t] + ("", " (jumbo)", " (mega)")[s], "weight", wts[t][s], lua_sum)
            for im, c in enumerate(imgs):
                if not c:
                    continue
                n = "%s #%d" % (c[5], im + 1)
                hit = lua_p.get((t, s, im))
                if hit is None:
                    sprites = {pos(v) for (tt, ss, _), (_, v) in lua_p.items() if (tt, ss) == (t, s)}
                    diff("booster", n, "variant sprite", (c[3], c[4]) in sprites, True)
                    continue
                k, v = hit
                loc_key = re.sub(r"_\d+$", "", k)
                diff("booster", n, "name", c[5], lua_loc_name(loc, "Other", loc_key, v["name"]))
                diff("booster", n, "cost", pack_costs()[c[1]], v["cost"])
                diff("booster", n, "sprite", (c[3], c[4]), pos(v))
                check_hint("booster", n, [l for l in c[6] if l], lua_loc(loc, "Other", loc_key),
                           [v["config"]["choose"], v["config"]["extra"]])
    for (t, s, im), (k, v) in sorted(lua_p.items()):
        if t >= len(bp) or s >= len(bp[t]) or im >= len(bp[t][s]) or not bp[t][s][im]:
            diff("booster", v["name"] + " #%d" % (im + 1), "exists in C", None, v["name"])

    # ---- enhancements (g_enhancement_names / g_enhancement_hint vs en-us.lua Enhanced) ----
    en_names = c_table("game.c", r"const char \*g_enhancement_names")
    en_hints = c_table("game.c", r"const char \*g_enhancement_hint")
    enh_keys = [None, "m_bonus", "m_mult", "m_wild", "m_glass", "m_steel", "m_stone", "m_gold", "m_lucky"]
    for i, k in enumerate(enh_keys):
        if k is None:
            continue
        lname = lua_loc_name(loc, "Enhanced", k, centers[k]["name"])
        diff("enhancement", en_names[i], "name", en_names[i], lname)
        check_hint("enhancement", en_names[i], [en_hints[i]], lua_loc(loc, "Enhanced", k),
                   enhanced_loc_vars(k, centers[k]))

    # ---- editions (g_edition_names / g_edition_hint vs en-us.lua Edition) ----
    ed_names = c_table("game.c", r"const char \*g_edition_names")
    ed_hints = c_table("game.c", r"const char \*g_edition_hint")
    ed_keys = ["e_base", "e_foil", "e_holo", "e_polychrome", "e_negative"]
    for i, k in enumerate(ed_keys):
        lname = lua_loc_name(loc, "Edition", k, centers[k]["name"])
        diff("edition", ed_names[i], "name", ed_names[i], lname)
        check_hint("edition", ed_names[i], [ed_hints[i]], lua_loc(loc, "Edition", k),
                   edition_loc_vars(k, centers[k]))

    # ---- seals (check presence in C tables vs en-us.lua Other *_seal) ----
    for k in ("gold_seal", "red_seal", "blue_seal", "purple_seal"):
        lname = lua_loc_name(loc, "Other", k, k)
        # Currently no g_seal_names / g_seal_hint table exists in src/game.c
        has_table = "g_seal_names" in gsrc
        diff("seal", lname, "exists in C", lname if has_table else None, lname)

    # ---- Numeric golden checks (Task 3) ----
    scoring_constants_audit(centers, loc, jt, sym_to_name)
    numeric_golden_audit(game, misc_lua, centers, tags)


def numeric_golden_audit(game_lua, misc_lua, centers, tags_lua):
    """Numeric golden checks: blind ante scaling, voucher values, shop rates, tag constants."""
    # 1. Blind base chip amounts per ante (scaling 1/2/3) + endless constants
    c_ante = c_table("core/stakes.c", r"static const [A-Za-z0-9_]+\s+g_stake_ante_amounts")
    m_gba = re.search(r"function get_blind_amount\(ante\)(.*?)\nend", misc_lua, re.S)
    assert m_gba, "get_blind_amount not found in misc_functions.lua"
    gba = m_gba.group(1)
    lua_amounts = [[int(x.strip()) for x in body.split(",") if x.strip()]
                   for body in re.findall(r"local amounts = \{([^}]+)\}", gba)]
    assert len(lua_amounts) == 3, "expected 3 ante scaling tables in get_blind_amount"
    for sc in range(3):
        diff("ante_amount", "scaling=%d ante 0" % (sc + 1), "chips", int(c_ante[sc][0]), 100)
        for ante in range(1, 9):
            diff("ante_amount", "scaling=%d ante %d" % (sc + 1, ante), "chips",
                 int(c_ante[sc][ante]), lua_amounts[sc][ante - 1])
    stakes_src = strip_comments(read(os.path.join(SRC, "core", "stakes.c")))
    f_endless = c_func_body(stakes_src, "stake_ante_base_score")
    diff("ante_amount", "endless formula", "k_b_d_consts",
         ("0.75 * c" in f_endless and "1.6 + pow" in f_endless and "1.0 + 0.2 * c" in f_endless), True)

    # 2. Voucher numeric effects & default shop rates
    vsrc = strip_comments(read(os.path.join(SRC, "core", "vouchers.c")))
    init_m = re.search(r"function Game:init_game_object\(\)(.*?)\nend", game_lua, re.S)
    assert init_m, "init_game_object not found in game.lua"
    init_body = init_m.group(1)

    def lua_init_num(key):
        m = re.search(r"\b" + key + r"\s*=\s*([0-9.]+)", init_body)
        assert m, "init_game_object key not found: " + key
        return float(m.group(1)) if "." in m.group(1) else int(m.group(1))

    f_disc = c_func_body(vsrc, "voucher_discount_percent")
    f_ed = c_func_body(vsrc, "voucher_edition_rate")
    f_int = c_func_body(vsrc, "voucher_interest_cap")
    f_tar = c_func_body(vsrc, "voucher_tarot_rate")
    f_pla = c_func_body(vsrc, "voucher_planet_rate")
    f_plc = c_func_body(vsrc, "voucher_playing_card_rate")
    f_shop = c_func_body(vsrc, "voucher_roll_shop_item_type")
    f_red = c_func_body(vsrc, "voucher_redeem")

    base_tarot = float(lua_init_num("tarot_rate"))
    base_planet = float(lua_init_num("planet_rate"))

    diff("voucher_num", "Base Cost", "cost", DEFINES["VOUCHER_BASE_COST"], centers["v_overstock_norm"]["cost"])
    diff("voucher_num", "Director's Cut", "reroll_cost", DEFINES["VOUCHER_BOSS_REROLL_COST"], centers["v_directors_cut"]["config"]["extra"])
    diff("voucher_num", "Clearance Sale", "discount_pct",
         int(re.search(r"VOUCHER_CLEARANCE_SALE.*?return\s+(\d+)", f_disc, re.S).group(1)),
         centers["v_clearance_sale"]["config"]["extra"])
    diff("voucher_num", "Liquidation", "discount_pct",
         int(re.search(r"VOUCHER_LIQUIDATION.*?return\s+(\d+)", f_disc, re.S).group(1)),
         centers["v_liquidation"]["config"]["extra"])
    diff("voucher_num", "Hone", "edition_rate",
         int(re.search(r"VOUCHER_HONE.*?return\s+(\d+)", f_ed, re.S).group(1)),
         centers["v_hone"]["config"]["extra"])
    diff("voucher_num", "Glow Up", "edition_rate",
         int(re.search(r"VOUCHER_GLOW_UP.*?return\s+(\d+)", f_ed, re.S).group(1)),
         centers["v_glow_up"]["config"]["extra"])
    diff("voucher_num", "Base Interest Cap", "cap",
         int(re.findall(r"return\s+(\d+);", f_int)[-1]), lua_init_num("interest_cap"))
    diff("voucher_num", "Seed Money", "cap",
         int(re.search(r"VOUCHER_SEED_MONEY.*?return\s+(\d+)", f_int, re.S).group(1)),
         centers["v_seed_money"]["config"]["extra"])
    diff("voucher_num", "Money Tree", "cap",
         int(re.search(r"VOUCHER_MONEY_TREE.*?return\s+(\d+)", f_int, re.S).group(1)),
         centers["v_money_tree"]["config"]["extra"])
    diff("voucher_num", "Tarot Merchant", "rate",
         round(float(re.search(r"VOUCHER_TAROT_MERCHANT.*?return\s+([0-9.]+)f?", f_tar, re.S).group(1)), 4),
         round(base_tarot * float(centers["v_tarot_merchant"]["config"]["extra"]), 4))
    diff("voucher_num", "Tarot Tycoon", "rate",
         round(float(re.search(r"VOUCHER_TAROT_TYCOON.*?return\s+([0-9.]+)f?", f_tar, re.S).group(1)), 4),
         round(base_tarot * float(centers["v_tarot_tycoon"]["config"]["extra"]), 4))
    diff("voucher_num", "Planet Merchant", "rate",
         round(float(re.search(r"VOUCHER_PLANET_MERCHANT.*?return\s+([0-9.]+)f?", f_pla, re.S).group(1)), 4),
         round(base_planet * float(centers["v_planet_merchant"]["config"]["extra"]), 4))
    diff("voucher_num", "Planet Tycoon", "rate",
         round(float(re.search(r"VOUCHER_PLANET_TYCOON.*?return\s+([0-9.]+)f?", f_pla, re.S).group(1)), 4),
         round(base_planet * float(centers["v_planet_tycoon"]["config"]["extra"]), 4))
    diff("voucher_num", "Magic Trick", "card_rate",
         float(re.search(r"VOUCHER_MAGIC_TRICK.*?return\s+([0-9.]+)f?", f_plc, re.S).group(1)),
         float(centers["v_magic_trick"]["config"]["extra"]))
    diff("voucher_num", "Reroll Surplus/Glut", "reroll_delta",
         int(re.search(r"VOUCHER_REROLL_GLUT:.*?reroll_cost\s*-\s*(\d+)", f_red, re.S).group(1)),
         centers["v_reroll_surplus"]["config"]["extra"])

    ae_src = strip_comments(read(os.path.join(SRC, "automated_events.c")))
    m_obs = re.search(r"voucher_observatory_matches.*?current_base_mult\s*\*=\s*([0-9.]+)", ae_src, re.S)
    diff("voucher_num", "Observatory", "xmult",
         float(m_obs.group(1)) if m_obs else None, float(centers["v_observatory"]["config"]["extra"]))

    # 3. Default shop rates
    diff("shop_rate", "joker_rate", "weight",
         float(re.search(r"joker_rate\s*=\s*(?:[^;?]*\?\s*)?([0-9.]+)f?", f_shop).group(1)), float(lua_init_num("joker_rate")))
    diff("shop_rate", "tarot_rate", "weight",
         float(re.findall(r"return\s+([0-9.]+)f?;", f_tar)[-1]), base_tarot)
    diff("shop_rate", "planet_rate", "weight",
         float(re.findall(r"return\s+([0-9.]+)f?;", f_pla)[-1]), base_planet)
    diff("shop_rate", "playing_card_rate", "weight",
         float(re.findall(r"return\s+([0-9.]+)f?;", f_plc)[-1]), float(lua_init_num("playing_card_rate")))

    # 4. Tag numeric constants
    tags_src = strip_comments(read(os.path.join(SRC, "core", "tags.c")))
    diff("tag_num", "Investment Tag", "dollars", DEFINES["TAG_INVESTMENT_REWARD"], tags_lua["tag_investment"]["config"]["dollars"])
    diff("tag_num", "Economy Tag", "max", DEFINES["TAG_ECONOMY_MAX_GAIN"], tags_lua["tag_economy"]["config"]["max"])
    diff("tag_num", "Juggle Tag", "h_size", DEFINES["TAG_JUGGLE_HAND_BONUS"], tags_lua["tag_juggle"]["config"]["h_size"])
    diff("tag_num", "Speed Tag", "skip_bonus", DEFINES["TAG_SKIP_MONEY_PER_SKIP"], tags_lua["tag_skip"]["config"]["skip_bonus"])
    diff("tag_num", "Orbital Tag", "levels", DEFINES["TAG_ORBITAL_LEVELS"], tags_lua["tag_orbital"]["config"]["levels"])
    m_topup = re.search(r"case TAG_TOP_UP:.*?top_up_jokers_to_create\s*\+=\s*(\d+)", tags_src, re.S)
    diff("tag_num", "Top-up Tag", "spawn_jokers", int(m_topup.group(1)) if m_topup else None,
         tags_lua["tag_top_up"]["config"]["spawn_jokers"])


def boss_colour(v):
    c = v.get("boss_colour")
    return c[1] if isinstance(c, tuple) else str(c)


def pack_costs():
    """Base pack price per size, from the switch in game_util_get_booster_price."""
    src = strip_comments(read(os.path.join(SRC, "game_util.c")))
    body = src[src.index("int game_util_get_booster_price"):][:600]
    return {DEFINES["BOOSTER_PACK_SIZE_" + n]: int(v)
            for n, v in re.findall(r"case BOOSTER_PACK_SIZE_(\w+):\s*base = (\d+);", body)}


def parse_hands(game):
    out = {}
    for m in re.finditer(r'\["([A-Za-z ]+)"\]\s*=\s*\{visible[^}]*?mult = (\d+),\s*chips = (\d+),[^}]*?l_mult = (\d+), l_chips = (\d+)', game):
        out[m.group(1)] = {"mult": int(m.group(2)), "chips": int(m.group(3)),
                           "l_mult": int(m.group(4)), "l_chips": int(m.group(5))}
    assert len(out) == 12, "hands table not parsed"
    return out


def scoring_constants_audit(centers, loc, jt, sym_to_name):
    """Per-joker constants hard-coded in automated_events.c AUTOMATED_EVENT_ADD_SCORE calls."""
    src = strip_comments(read(os.path.join(SRC, "automated_events.c")))
    lua_by_name = {norm_name(lua_loc_name(loc, "Joker", k, v["name"])): v
                   for k, v in centers.items() if isinstance(v, dict) and v.get("set") == "Joker"}
    chunks = re.split(r"\n\s*case JOKER_TYPE_(\w+):", src)
    seen = {}
    for i in range(1, len(chunks), 2):
        sym, body = chunks[i], chunks[i + 1][:900]
        m = re.search(r"AUTOMATED_EVENT_ADD_SCORE,\s*7,\s*(-?\d+),\s*(-?\d+),\s*(-?\d+),\s*(-?\d+),", body)
        if not m or sym in seen:
            continue
        seen[sym] = tuple(int(g) for g in m.groups())
    count("score_const", 0)
    for sym, (chips, mult, xmult, money) in sorted(seen.items()):
        name = sym_to_name.get(norm_name(sym))
        lj = lua_by_name.get(norm_name(name or ""))
        if not lj:
            continue
        cfg = lj.get("config", {})
        ex = cfg.get("extra")
        expect = lua_expected(cfg, ex)
        for fld, got in (("chips", chips), ("mult", mult), ("xmult*100", xmult), ("money", money)):
            if got and fld in expect:
                diff("score_const", name, fld, got, expect[fld])
            elif got and fld not in expect and (not expect):
                continue


def lua_expected(cfg, ex):
    """Flat per-trigger values from a vanilla config (only when it is unambiguous)."""
    out = {}

    def num(x):
        return x if isinstance(x, (int, float)) and not isinstance(x, bool) else None

    if num(cfg.get("mult")) is not None:
        out["mult"] = int(cfg["mult"])
    if num(cfg.get("t_mult")) is not None:
        out["mult"] = int(cfg["t_mult"])
    if num(cfg.get("t_chips")) is not None:
        out["chips"] = int(cfg["t_chips"])
    if num(cfg.get("Xmult")) is not None:
        out["xmult*100"] = int(round(cfg["Xmult"] * 100))
    if isinstance(ex, dict):
        for a, b in (("s_mult", "mult"), ("mult", "mult"), ("chips", "chips"), ("chip_mod", "chips"),
                     ("Xmult", "xmult*100"), ("x_mult", "xmult*100")):
            if num(ex.get(a)) is not None and b not in out:
                out[b] = int(round(ex[a] * (100 if b == "xmult*100" else 1)))
    return out


def main():
    verbose = "-v" in sys.argv[1:]
    audit()
    unexplained = [d for d in DIFFS if d[5] is None]
    explained = [d for d in DIFFS if d[5] is not None]
    print("audited: " + ", ".join("%s=%d" % kv for kv in sorted(CHECKED.items())))
    rows = DIFFS if verbose else unexplained
    if rows:
        print("%-12s %-22s %-14s %-44s %-44s %s" % ("KIND", "ITEM", "FIELD", "PORT (C)", "VANILLA (Lua)", "STATUS"))
        for k, item, field, cv, lv, wl in rows:
            status = ("whitelisted:" + wl[0]) if wl else "UNEXPLAINED"
            print("%-12s %-22s %-14s %-44s %-44s %s" % (k, item[:22], field[:14], str(cv)[:44], str(lv)[:44], status))
    by_cat = {}
    for d in explained:
        cat = d[5][0]
        by_cat[cat] = by_cat.get(cat, 0) + 1
    cat_summary = ", ".join("%s=%d" % kv for kv in sorted(by_cat.items()))
    print("%d whitelisted difference(s) from tools/audit_whitelist.txt (%s)" % (len(explained), cat_summary))
    print("0 unexplained differences" if not unexplained else "%d UNEXPLAINED difference(s)" % len(unexplained))
    return 1 if unexplained else 0


if __name__ == "__main__":
    sys.exit(main())
