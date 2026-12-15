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
// The run: one star's attempt (galaxy.c galaxy_track)
typedef struct {
    char stage[33];
    int scenario;
    uint32_t frames;        // game frames since it began
    int jumps, spins, crouches;  // presses
    int deaths, hits;       // lives lost, hits taken
    uint32_t modes;         // a bit per power-up had (PlayerMode)
    int entered[32];        // how many times each was taken on
    int most_coins, most_bits, most_purple;
    // (the tracker's own)
    int miss0, last_health, last_mode, last_status, clears0[16];
    uint32_t jump0, spin0, crouch0;
} GxRun;
const GxRun *gx_run(void);  // the run now (NULL: in none)
uint64_t gx_run_record(void);  // the game's record of the stage being played (Galaxy 2: PlayResultInStageHolder)
int gx_run_coins(void), gx_run_bits(void), gx_run_purple(void);
// A star collected, again too: what the run was like then
typedef struct {
    char galaxy[33];
    int star;
    uint32_t frames;
    int jumps, spins, deaths, hits;
    uint32_t modes;
    int entered[32];
    int mode, health;       // Mario's as he took it
    int bits, coins, purple;
} GxClear;
void ach_on_clear(const GxClear *c);  // (runtime/hle/ach_list.c)
