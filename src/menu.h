#pragma once

// menu.h — title screen, New Run, Options and pause menu. While menu_is_active()
// main.c calls menu_update()/menu_draw() instead of game_update()/game_draw().

#include <stdbool.h>

// Loads the title logo and opens the title screen; call once after the archive and draw code are ready.
void menu_init();
bool menu_is_active();
bool menu_quit_requested();
void menu_update();
void menu_draw();

// START during a run.
void menu_open_pause();
// After a run ends (You Win / Game Over): the New Run screen.
void menu_open_new_run();
