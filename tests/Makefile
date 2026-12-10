# Host test suite — compiles src/core + tests with MinGW gcc.
# Usage: mingw32-make -f tests/Makefile   (or .\build_tests.ps1)

CC = gcc
CFLAGS = -Wall -Wextra -Wno-unused-parameter -O2 -std=c99

CORE = ../src/core/rng.c \
       ../src/core/hands.c \
       ../src/core/format.c \
       ../src/core/shop.c \
       ../src/core/cashout.c \
       ../src/core/scoring.c \
       ../src/core/save.c

TESTS = test_main.c \
        test_hands.c \
        test_rng.c \
        test_pricing.c \
        test_save.c \
        test_cashout.c \
        test_scoring.c

tests_run.exe: $(CORE) $(TESTS)
	$(CC) $(CFLAGS) -I../src -o tests_run.exe $(CORE) $(TESTS) -lm

clean:
	del tests_run.exe

.PHONY: clean
