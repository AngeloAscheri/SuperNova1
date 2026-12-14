// Fast-forward and skipping cutscenes (runtime/hle/skip.c)
#pragma once
#include <stdbool.h>
#include <stdint.h>

int game_speed(void);               // 1: as it is, 2 and up: times as fast, 0: as fast as it goes (a scene being skipped)
void speed_hold(bool on);           // fast-forward's key or buttons
bool skip_running(void);            // a scene runs to its end out of sight: the picture's black
bool skip_hint(void);               // a button was pressed in a scene that Start would skip
void skip_frame(void);              // each of the game's frames
uint64_t skip_input(uint64_t b);    // the buttons the game is about to get -> those it gets
