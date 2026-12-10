"""host measurement: texture memory and cache size, mirroring draw.c game_init_draw + menu logo.

Usage: python -I scripts/texture_budget.py path/to/Balatro.exe
Reads only PNG headers (IHDR) from the zip appended to the exe. Prints per-image decoded RGBA
(transient during boot), the resident 4444 texture bytes (power of 2, capped at 512 like
graphics.c get_closest_power_of_2), and the derived cache file size on the Memory Stick.
"""
import struct
import sys
import zipfile

CW, CH = 69 + 2, 93 + 2      # TEXTURE_CARD_WIDTH/HEIGHT + 2 (draw.c)
BW, BH = 32 + 2, 32 + 2      # BLIND_CHIP_WIDTH/HEIGHT + 2
P = "resources/textures/1x/"

# (entry, list of (start_x, start_y) slices) as in draw.c / menu.c
SLICES = [
    ("Enhancers.png", [(0, 0)]),
    ("8BitDeck.png", [(0, 0), (CW * 7, 0)]),
    ("Jokers.png", [(i * CW * 7, j * CH * 5) for i in range(2) for j in range(4)]),
    ("gamepad_ui.png", [(0, 0)]),
    ("Tarots.png", [(i * CW * 7, j * CH * 5) for i in range(2) for j in range(2)]),
    ("boosters.png", [(0, j * CH * 5) for j in range(2)]),
    ("BlindChips.png", [(i * BW * 15, j * BH * 15) for i in range(2) for j in range(3)]),
    ("ShopSignAnimation.png", [(0, 0)]),
    ("ui_assets.png", [(0, 0)]),
    ("Vouchers.png", [(i * CW * 7, 0) for i in range(2)]),
    ("tags.png", [(0, 0)]),
    ("stickers.png", [(0, 0)]),
    ("chips.png", [(0, 0)]),
    ("balatro.png", [(0, 0)]),
]


def pow2(x):
    r = 1
    while r < x and r != 512:
        r *= 2
    return r


def main(exe):
    z = zipfile.ZipFile(exe)
    tot_rgba = tot_tex = tot_cache = peak = 0
    print(f"{'image':24} {'w x h':>11} {'RGBA KB':>8} {'tex KB':>7} {'cache KB':>8}")
    for name, slices in SLICES:
        with z.open(P + name) as f:
            head = f.read(24)
        w, h = struct.unpack(">II", head[16:24])
        rgba = w * h * 4
        tex = sum(pow2(w - x) * pow2(h - y) * 2 for x, y in slices)
        cache = rgba + 28
        tot_rgba += rgba
        tot_tex += tex
        tot_cache += cache
        peak = max(peak, tot_tex + rgba)  # textures so far (incl. these slices) + decoded image still alive
        print(f"{name:24} {w:>5} x {h:<5} {rgba // 1024:>8} {tex // 1024:>7} {cache // 1024:>8}")
    print(f"{'total':24} {'':>11} {tot_rgba // 1024:>8} {tot_tex // 1024:>7} {tot_cache // 1024:>8}")
    print(f"boot peak (all textures + largest decode in flight): {peak // 1024} KB")


if __name__ == "__main__":
    main(sys.argv[1])
