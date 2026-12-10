#pragma once

// selftest.h — in-engine self-test (make AUTOTEST=1 only). Drives the real game
// loop frame by frame with injected pad input, writes one line per check to
// selftest.log ("PASS|FAIL <suite>/<name> <detail>"), totals to
// selftest_done.txt, then returns so main() exits through sceKernelExitGame.
// settings.ini: selftest_shard = i, selftest_shards = n (cases i, i+n, ...).

#include <stdbool.h>

void selftest_run();

// main.c: one main-loop iteration (audio, input, menu or game update, optional draw).
void main_frame(bool draw);
// input.c: buttons ORed into the pad on the next input_update().
void input_inject(unsigned buttons);
// menu.c: close whatever menu screen is open.
void menu_test_close();
