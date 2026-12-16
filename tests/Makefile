# Host test suite — compiles src/core + the real engine sources + tests with MinGW gcc.
# Usage: mingw32-make -f tests/Makefile   (or .\build_tests.ps1)
# gnu99 + the PSP header stubs in psp_stub/ let game.c, game_util.c, automated_events.c ... run unchanged
# on the host. tools/run_all.py is the strict build (warnings, coverage, data audit).

CC = gcc
CFLAGS = -w -O2 -std=gnu99 -Ipsp_stub

CORE = ../src/core/rng.c \
       ../src/core/hands.c \
       ../src/core/format.c \
       ../src/core/shop.c \
       ../src/core/cashout.c \
       ../src/core/scoring.c \
       ../src/core/spectral.c \
       ../src/core/jokers.c \
       ../src/core/blinds.c \
       ../src/core/vouchers.c \
       ../src/core/tags.c \
       ../src/core/decks.c \
       ../src/core/stakes.c \
       ../src/core/save.c \
       ../src/core/save_pack.c \
       ../src/core/audio_mix.c \
       ../src/core/flow.c \
       ../src/core/profile.c \
       ../src/core/texcache.c \
       ../src/core/challenges.c

ENGINE = ../src/game.c \
         ../src/game_util.c \
         ../src/automated_events.c \
         ../src/entity_event.c \
         ../src/ini.c \
         host_stubs.c

TESTS = test_main.c \
        test_hands.c \
        test_rng.c \
        test_pricing.c \
        test_save.c \
        test_cashout.c \
        test_scoring.c \
        test_spectrals.c \
        test_jokers.c \
        test_blinds.c \
        test_vouchers.c \
        test_tags.c \
        test_decks.c \
        test_stakes.c \
        test_audio.c \
        test_flow.c \
        test_music.c \
        test_format.c \
        test_game.c \
        test_robust.c \
        test_rates.c \
        test_reorder.c \
        test_persist.c \
        test_audit.c \
        test_popups.c \
        test_jokers_extra.c \
        test_texcache.c \
        test_challenges.c \
        test_challenge_wiring.c \
        test_challenge_rules.c

tests_run.exe: $(CORE) $(ENGINE) $(TESTS)
	$(CC) $(CFLAGS) -I../src -o tests_run.exe $(CORE) $(ENGINE) $(TESTS) -lm

# Real src/save_utility.c against a fake Saved Data Utility: profile slot isolation, persistence, fallback.
su_slots_test.exe: $(CORE) $(ENGINE) ../src/save_utility.c su_slots_test.c
	$(CC) -Ipsp_stub_su $(CFLAGS) -DHOST_REAL_SAVE_UTILITY -I../src -o su_slots_test.exe $(CORE) $(ENGINE) ../src/save_utility.c su_slots_test.c -lm

test_rates.exe: $(CORE) $(ENGINE) test_rates.c
	$(CC) $(CFLAGS) -DTEST_RATES_STANDALONE -I../src -o test_rates.exe $(CORE) $(ENGINE) test_rates.c -lm

clean:
	del tests_run.exe test_rates.exe

.PHONY: clean
