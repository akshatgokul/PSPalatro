# PSPalatro

A fan port of **Balatro** for the **Sony PlayStation Portable**, written in C
on the PSPSDK. It follows the balance of **Balatro Update 1.0.1f** and has
been tested on real PSP hardware and in PPSSPP.

This is an unofficial, non-profit tribute. It is **not** endorsed by or
affiliated with LocalThunk or Playstack. You must own Balatro (the Windows
version) to use it: PSPalatro reads its art, sound and font from your own
`Balatro.exe` at runtime and ships none of them.

If you like what you see, buy the real game:

[![Balatro on Steam](https://custom-icon-badges.demolab.com/badge/Balatro%20on%20Steam-194c84?logo=steam&logoColor=fff)](https://store.steampowered.com/app/2379780/Balatro/)
[![Balatro on Humble Bundle](https://img.shields.io/badge/Balatro%20on%20Humble%20Bundle-%23494F5C.svg?logo=HumbleBundle&logoColor=white)](https://www.humblebundle.com/store/balatro)

| Title | Profile selector (P2 focused) |
| --- | --- |
| ![Title screen](docs/screenshots/title.png) | ![Profile box at the bottom left of the title screen, P2 focused](docs/screenshots/profiles.png) |

| Challenges | Round | Challenge run (The Omelette) |
| --- | --- | --- |
| ![Challenges list and details](docs/screenshots/challenges.png) | ![A round in progress](docs/screenshots/round.png) | ![The Omelette challenge run](docs/screenshots/challenge-run.png) |

## What is in the game

- The full run loop: blinds, shop (jokers, boosters, vouchers), skip tags,
  cash-out, endless mode and seeded runs
- All 150 jokers, 30 blinds, 32 vouchers, 24 skip tags, 18 spectrals, and card
  seals, enhancements and editions
- All 15 decks and 8 stakes, with Eternal, Perishable and Rental stickers
- All 20 challenges (Play > Challenges), saved and restored like any run
- Hand reordering: R picks up the highlighted card, Left/Right moves it,
  Cross drops it, Circle cancels
- Run info, full and remaining deck views, pause menu and Options
- Music (5 tracks) and sound effects, played from your own `Balatro.exe`
- Three save profiles (P1 to P3), each with its own stats and run, and native
  PSP saves with Continue
- A decoded-texture cache, so every launch after the first is fast

Not every rule matches the original. Known gaps are listed in
[KNOWN_ISSUES.md](KNOWN_ISSUES.md). For card effects and game rules, the
[Balatro Wiki](https://balatrowiki.org/) is the reference.

## Status

- Tested on a real PSP: boot, a full run, Save / Continue through the
  native Saved Data Utility, and switching between the three profiles.
- Values follow [Update 1.0.1f](https://balatrowiki.org/w/Update_1.0.1f):
  ante score tables, stake stickers, planet levels, and joker costs, rarities
  and effects.
- Host tests: 28 suites, 595 cases. In-engine self-tests in PPSSPP: 9957
  checks, 0 failures.

## Install

Release zips contain only `EBOOT.PBP`, `editions.png` and `settings.ini`.
**`Balatro.exe` is never distributed.**

1. Create `ms0:/PSP/GAME/PSPalatro/` on your Memory Stick.
2. Copy `EBOOT.PBP`, `editions.png` and `settings.ini` into it.
   `editions.png` is required for the game to start.
3. Copy your own `Balatro.exe` into the same folder.
4. Edit `settings.ini` if you want to (see Configuration).

The first launch is slow. The game extracts and decodes every texture from your
`Balatro.exe` on the PSP CPU and stores the result in a `cache/` folder next to
`EBOOT.PBP` (about 14 MB). Later launches read that cache. Each cached file is
keyed by the CRC of its asset, so a new Balatro version rebuilds it on its own,
and a damaged file is ignored and rebuilt. If the Memory Stick is full or
locked, the game still starts, slowly, and says so. Deleting `cache/` is always
safe.

You need about 14 MB free for `cache/`, plus under 1 MB for the save.

## Controls

- D-pad: move. Cross: select or confirm. Square: play hand. Triangle:
  discard. Circle: clear selection.
- L / R: sell, use or buy where shown. On the run info screen they switch tabs.
- START: pause menu (Resume / New Run / Options / Main Menu).
- New Run screen: Left/Right picks the deck, Up/Down the stake, Square edits
  the seed, Triangle resets it to random.

## Configuration

`settings.ini` accepts these entries:

- `archive_file_name` (string): name of the Balatro executable
- `seed` (string, up to 15 characters): seed for the deterministic RNG; the
  same seed always gives the same run
- `hand_size`, `hands`, `discards`, `wealth`: starting hand size, hands,
  discards and money
- `joker_slots`, `consumable_slots`: starting slots
- `shop_item_slots`, `shop_booster_slots`: shop slots
- `audio` (boolean): audio on or off (best used with `overclock`)
- `move_cards` (boolean): card oscillation on or off
- `overclock` (boolean): run the CPU and bus at 333 MHz; this may drain the
  battery faster
- `ante_score_scaling` (1 to 3): how the ante score scales
- `speed` (1 to 5): how fast scoring plays
- `deck` (0 to 14), `stake` (0 to 7): defaults on the New Run screen
- `music_volume`, `sfx_volume` (0 to 10)
- `high_contrast` (boolean): use the high contrast card deck; applies on the
  next launch
- `unlock_all` (boolean, default true): all stakes selectable; when off, a win
  on a stake unlocks the next one

The Options screen edits `speed`, `move_cards`, `overclock`, `high_contrast`,
`unlock_all` and both volumes, and keeps every other line of the file.

## Saves

Run checkpoints and profile data go through the native PSP Saved Data Utility
(`sceUtilitySavedata`), so they appear in the XMB with PSPalatro's icon and
background.

- Profiles: three, P1 to P3, each with its own stats and its own run. The box
  at the bottom left of the title screen shows the active one. Triangle cycles
  P1, P2, P3 from anywhere on the title screen; Left focuses the box and Cross
  cycles too. Switching drops the active run, so a HOME or sleep snapshot never
  lands in another profile. The choice is remembered in `slot.dat` next to
  `EBOOT.PBP`. Settings from Options are shared by all profiles.
- Location: one native save per profile, `ms0:/PSP/SAVEDATA/PSPALATRO0000/`
  (P1), `PSPALATRO0001/` (P2) and `PSPALATRO0002/` (P3). In PPSSPP the same
  folders sit under `<memstick>/PSP/SAVEDATA/`. P1 is the original save, so an
  existing save and the legacy import carry over to P1.
- Contents: one versioned, checksummed `SAVE.BIN` per profile with its run
  checkpoint (used by Continue) and profile stats (runs, wins, best ante, stake
  unlocks)
- The run is checkpointed on entering Blind Select, entering the shop and at
  the start of each round. Quitting from the pause menu saves at Blind Select.
  A finished run clears the checkpoint and keeps the profile.
- Legacy `save.dat` and `profile.dat` files next to `EBOOT.PBP` are imported
  into P1 once, without being modified or deleted. If the utility is
  unavailable, the game falls back to writing those files (`save1.dat` and
  `profile1.dat` for P2, `save2.dat` and `profile2.dat` for P3).

## Building

**Docker (recommended).** No local PSPSDK needed:

- Linux or macOS: `./build.sh`
- Windows: `.\build.ps1` (starts Docker Desktop if needed)

Both run `docker run --rm -v "${PWD}:/work" -w /work pspdev/pspdev:latest make`.

**Local PSPSDK.** Install the [PSPSDK](https://pspdev.github.io/pspsdk/), make
sure `libzip`, `vorbis`, `liblzma` and `stb` are installed (for example with
`psp-pacman`), then run `make`.

The game logic in `src/core/` has no platform headers, so it is also built and
tested on the host with plain GCC:

```
.\build_tests.ps1          # Windows (C:\MinGW\bin\gcc.exe, falls back to PATH)
mingw32-make -C tests      # or the tests Makefile
```

The tests cover poker hand evaluation, the seeded RNG streams, shop pricing,
cash-out, jokers, stakes, challenges and save serialization.

## Release checklist

1. Run `sh scripts/build_hash.sh`. It builds twice in Docker and must print
   `reproducible`; it writes `EBOOT.PBP.sha256`.
2. Check the version on the first boot line (`PSPalatro <VERSION>`, set in the
   `Makefile`).
3. Ship `EBOOT.PBP`, `editions.png` and `settings.ini`. Never ship
   `Balatro.exe` or `cache/`.
4. On a real PSP, check one ante including save at Blind Select, sleep and
   wake, HOME quit then Continue, and pulling the Memory Stick mid-run.
5. On a 32 MB model (PSP-1000), boot an `AUTOTEST=1` build (writes
   `memory.txt`) or a `DEBUG=1` build; `largest free block` must be at least
   4096 KB.

## Credits

Balatro is made by LocalThunk and published by Playstack. The soundtrack is
by LouisF and the font is m6x11plus by Daniel Linssen. None of their assets
are in this repo; they come from your own copy of the game.

The port itself has been passed around a few times:

- [InternalRegister](https://github.com/internalregister) wrote the original
  PSPalatro: the engine, renderer and game loop.
- [Wheeler (GreenNinja2525)](https://github.com/GreenNinja2525) kept a fork
  going with build workflow and README work.
- [Luxotick](https://github.com/Luxotick/pspalatro) kept it alive in his own
  fork with fixes and new features. Thanks, that fork was a big help.
- [Onseshigo](https://github.com/Onseshigo) split the code into a testable
  core and added the joker table, seals, Docker builds, saves and audio.
- [akshatgokul](https://github.com/akshatgokul) did the 1.0.1f balance pass,
  challenges, hand reordering, the texture cache and native saves.

Built with the [PSPDEV](https://pspdev.github.io/) toolchain, stb,
libvorbis/libogg, libzip, liblzma and Mbed TLS, and tested in
[PPSSPP](https://www.ppsspp.org/). Card values come from the
[Balatro Wiki](https://balatrowiki.org/).

## Disclaimer

PSPalatro is a non-profit fan project, made as a tribute to Balatro. It is not
meant to infringe on or draw sales from the full game or any work by
LocalThunk or Playstack. All rights are reserved to their respective holders.
You must own the original game to use this software.
