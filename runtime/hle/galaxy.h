// What's read of the game for the achievements (runtime/hle/galaxy.c): the file being played and Mario
#pragma once
#include <stdbool.h>
#include <stdint.h>

bool gx_flag(int i);             // an event flag (the game's own table's order)
int gx_value(int i);             // an event value
int gx_play_u8(unsigned off);    // the player's status (GameDataPlayerStatus)
int gx_play_u16(unsigned off);
int gx_bank(void);               // Galaxy 2: the Star Bits with Banktoad
bool gx_luigi_file(void);        // Galaxy: Luigi's file is played
int gx_stars(const char *galaxy);  // the stars it has: bit n-1 for its star n
int gx_star_flags(const char *galaxy, int scenario);  // Galaxy 2: a star's flags
uint32_t gx_best_time(const char *galaxy, int scenario);  // Galaxy 2: its best time, frames (0: none)
int gx_galaxy_flags(const char *galaxy);
void galaxy_dump(void);
uint64_t gx_mario(void);         // MarioActor (0: none now)
int gx_mode(void);               // his power-up (PlayerMode), -1: no Mario
int gx_health(void), gx_max_health(void);
