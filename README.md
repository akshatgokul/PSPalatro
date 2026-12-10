## InternalRegister (original developer of the project)
## Onseshigo (fork)
## [akshatgokul](https://github.com/akshatgokul) (fork)
# <ins>PSPalatro</ins>

This is a **limited** fan-recreation of the game **Balatro** for **Sony's Playstation Portable** console.

The project is for <ins>legitimate owners of a copy of **Balatro**</ins> who wish to experience a partial implementation of the game on the PSP.


<a href="https://www.youtube.com/watch?v=qRNbH5ELMnE">
 <!--<p align="center">-->
  <img width="520" height="350" src="https://img.youtube.com/vi/qRNbH5ELMnE/0.jpg"(https://www.youtube.com/watch?v=qRNbH5ELMnE)>
 <!--/p>-->
</a>

### <ins>Disclaimer:</ins> This project is <ins>NOT</ins> endorsed by or affiliated with Playstack or LocalThunk
#### This is a non-profit fan project solely aimed to recreate a minimal version of Balatro on the PlayStation Portable as a tribute to the full Balatro and is not intended to infringe or draw sales away from the full game's release or any of the established works by <ins>Playstack and LocalThunk</ins>.
#### <ins>All rights are reserved to their respective holders.</ins>

#### You <ins>MUST</ins> own the original game in order to use this software, namely the <ins>Windows</ins> version (it hasn't been tested with any other version).

### <ins>Buy the official full version from these sources below:</ins>

[![Balatro on Steam](https://custom-icon-badges.demolab.com/badge/Balatro%20on%20Steam-194c84?logo=steam&logoColor=fff)](https://store.steampowered.com/app/2379780/Balatro/)
[![Balatro on Humble Bundle](https://img.shields.io/badge/Balatro%20on%20Humble%20Bundle-%23494F5C.svg?logo=HumbleBundle&logoColor=white)](https://www.humblebundle.com/store/balatro?srsltid=AfmBOoqS2De8T4kizzWxJS1pbvQosJ_bYCl4qvC6LA1YLPAh4sZ8vJqO)

## <ins>Original Description:</ins>

I did this for fun in whatever free time I managed to get.
<ins>There is **no** roadmap and **no** plans for future updates, they may come or not, I will try to fix bugs whenever I can.</ins>
Not all implemented rules match the original game exactly, some of them I couldn't find information on (i.e. the probabilities of certain events).

### <ins>Screenshots</ins>

| Title | Challenges |
| --- | --- |
| ![Title screen](docs/screenshots/title.png) | ![Challenges list and details](docs/screenshots/challenges.png) |

| Round | Challenge run (The Omelette) |
| --- | --- |
| ![A round in progress](docs/screenshots/round.png) | ![The Omelette challenge run](docs/screenshots/challenge-run.png) |

### <ins>Status</ins>

Tested on real PSP hardware (boot, a full run, Save / Continue through the native Saved Data Utility). Values and balancing follow **Balatro Update 1.0.1f** ([balatrowiki.org](https://balatrowiki.org/w/Update_1.0.1f)): ante score tables, stake stickers, planet levels, joker costs, rarities and effects. Host tests: 28 suites, 595 cases. In-engine self-tests in PPSSPP: 9957 checks, 0 failures.

Release zips hold only `EBOOT.PBP`, `editions.png` and `settings.ini`. **`Balatro.exe` is never distributed**: you supply your own copy.

### <ins>Features Implemented Now:</ins>
- Main in-game loop, shop (singles, boosters, vouchers), skip tags
- All 150 Jokers, 30 Blinds, 32 Vouchers, 24 Skip Tags, 18 Spectrals, card seals/enhancements/editions
- All 15 Decks and 8 Stakes (with Eternal/Perishable/Rental stickers), Endless Mode, seeded runs
- Title screen, New Run screen (deck, stake, seed), pause menu and Options
- Save / Continue: the run is checkpointed on entering Blind Select, entering the Shop and at the start of each round
- Background music (5 tracks) and sound effects played from your own Balatro executable
- Full and remaining deck view, run info (L/R switches poker hands / blinds / vouchers)
- Natural negative jokers
- All 20 Challenges with their rules (Play > Challenges), saved and restored like normal runs
- Reorder your hand: R picks up the highlighted card, Left/Right moves it, Cross drops it, Circle cancels
- Decoded-texture cache (`cache/`) so launches after the first are fast

### <ins>Controls</ins>
- D-pad: move, Cross: select/confirm, Square: play hand, Triangle: discard, Circle: clear selection
- L / R triggers: sell / use or buy (where shown); in the run info screen they flip between its tabs
- START: pause menu (Resume / New Run / Options / Main Menu)
- New Run screen: Left/Right picks the Deck, Up/Down the Stake, Square edits the seed, Triangle resets it to Random

#### Refer to the Balatro Wiki for better understand of card effects and game features:
<a href="https://balatrowiki.org/">
  <img src="https://custom-icon-badges.demolab.com/badge/Balatro%20Wiki-194c84?logo=bigjoker&logoColor=fff" alt="Balatro Wiki" width="125">
</a>

## **<ins>Build Instructions</ins>**

**Option A — Docker (recommended):** builds `EBOOT.PBP` without a local PSPSDK.

- Linux/macOS: `./build.sh`
- Windows: `.\build.ps1` (starts Docker Desktop if needed)

Both wrap: `docker run --rm -v "${PWD}:/work" -w /work pspdev/pspdev:latest make`

**Option B — local PSPSDK:**

1. Install the PSPSDK (link [here](https://pspdev.github.io/pspsdk/))
2. Check if the following packages are installed for the PSPSDK (using for example psp-pacman):
    - `libzip`
    - `vorbis`
    - `liblzma`
    - `stb`
3. Run `make`

The project now compiles as ordinary modular translation units (no unity
build); the portable game logic lives in `src/core/` and is shared with the
host test suite.

## **<ins>Host Test Suite</ins>**

`src/core/` contains no platform headers, so the game logic is testable with a
plain host GCC (MinGW):

```
.\build_tests.ps1          # Windows (uses C:\MinGW\bin\gcc.exe, falls back to PATH)
mingw32-make -C tests      # or the tests/Makefile
```

Runs regression tests for poker hand evaluation (vanilla rules incl. ace-low
straights, Four Fingers, Shortcut, Smeared, Stone cards), the seeded RNG
streams, shop pricing, end-of-round payouts, and save serialization.

## **<ins>Run Instructions</ins>**

1. Copy `EBOOT.PBP` and the files in the `assets` folder to a folder for the game in your PSP (the **`editions.png`** file is required for the game to start).
2. Copy your official Balatro copy executable to that same folder.
3. Modify the `settings.ini` file (see below for details). `(optional)`

The first launch takes a while: the game extracts and decodes every texture
from your Balatro executable on the PSP CPU and stores the decoded images in a
`cache/` folder next to `EBOOT.PBP` (about 14 MB). Later launches read that cache
instead. Each cached file is keyed by its asset's CRC in the executable, so a new
Balatro version rebuilds it on its own; a damaged file is ignored and rebuilt. If the
Memory Stick is full or locked, the game still starts (slowly) and says so. Deleting
`cache/` is always safe.

## <ins>Deploy checklist</ins>

1. `sh scripts/build_hash.sh` builds twice in Docker and must print `reproducible`; it writes
   `EBOOT.PBP.sha256`. Keep that hash with the release.
2. Check the version on the first boot line (`PSPalatro <VERSION>`, set in the `Makefile`).
3. Folder `ms0:/PSP/GAME/PSPalatro/`: `EBOOT.PBP`, everything from `assets/` (incl.
   `editions.png`, `settings.ini`), and your own `Balatro.exe`. Never ship `Balatro.exe` or `cache/`.
4. Free space: about 14 MB for `cache/` plus the save (under 1 MB).
5. First boot shows the yellow "building the texture cache" note; the second boot must skip it.
6. Verified on a real PSP: one ante, including save at Blind Select, sleep and wake, HOME quit then
   Continue, pulling the Memory Stick mid-run (red banner, run keeps going, saves again once it is
   back; music and new booster art read `Balatro.exe` and may fail while it is out), battery level
   after the ante, and the same with `overclock = true`.
7. 32 MB model (PSP-1000): boot an `AUTOTEST=1` build (writes `memory.txt`) or `DEBUG=1` (stdout);
   `largest free block` after boot must be at least 4096 KB.

## <ins>Configuration</ins> (`settings.ini` file)

The `settings.ini` file can have the following entries:
- archive_file_name (string) - the name of Balatro executable
- seed (string, up to 15 chars) - run seed for the deterministic RNG; the same seed always produces the same run
- hand_size (number) - initial hand size
- hands (number) - initial hands
- discards (number) - initial discards
- wealth (number) - initial wealth ($)
- joker_slots (number) - initial joker slots
- consumable_slots (number) - initial consumable slots
- shop_item_slots (number) - initial shop single slots
- shop_booster_slots (number) - initial shop booster slots
- audio (boolean) - turn audio on or off (it is advisable to use with overclock)
- move_cards (boolean) - turn card oscillation on or off
- overclock (boolean) - set the CPU and BUS clocks to 333Mhz, which I believe it to be fine for the PSP, it may however drain the battery faster
- ante_score_scaling (int) - how the ante score scales (values from 1 to 3)
- speed (int) - how fast scoring is (values from 1 to 5)
- deck (int) - default deck on the New Run screen (0-14)
- stake (int) - default stake on the New Run screen (0-7)
- music_volume / sfx_volume (int) - volumes from 0 to 10
- high_contrast (boolean) - use the high contrast card deck (`8BitDeck_opt2.png`); applies on the next launch
- unlock_all (boolean) - all stakes selectable (default true); off = a win on a stake unlocks the next one

The Options screen (title and pause menu) edits `speed`, `move_cards`, `overclock`,
`high_contrast`, `unlock_all` and both volumes and writes them back to `settings.ini`,
keeping every other line.

## <ins>Save files</ins>

Run checkpoints and profile data are saved via the native PSP Savedata Utility (`sceUtilitySavedata`)
so they appear in the XMB **Saved Data Utility** menu with PSPalatro's icon and background:
- **Location:** `ms0:/PSP/SAVEDATA/PSPALATRO0000/` (in PPSSPP: `<memstick>/PSP/SAVEDATA/PSPALATRO0000/`).
- **Contents:** a single versioned, checksummed container (`SAVE.BIN`) holding both the active run
  checkpoint (used by **Continue**) and cumulative profile stats (runs played, wins, best ante, and
  stake unlocks when `unlock_all = false`). Quitting from the pause menu saves at Blind Select;
  elsewhere the last checkpoint stands. A finished run clears the checkpoint while keeping the profile.
- **Automatic migration & fallback:** on first launch with legacy `save.dat` or `profile.dat` files
  next to `EBOOT.PBP`, PSPalatro imports them into native savedata automatically without modifying or
  deleting the old files. If the PSP savedata utility is unavailable, it falls back to writing
  `save.dat` and `profile.dat` next to `EBOOT.PBP`.

