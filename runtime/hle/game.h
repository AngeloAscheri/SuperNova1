// The game being played (runtime/hle/game.c).
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    const char *id;        // its folder: extracted/<id>, save/<id>
    const char *name;
    uint64_t title;        // the console's program id
    const char *build_id;  // main's, the version this port is made for (its first 16 digits)
} GameInfo;

const GameInfo *game_info(void);
bool game_select(const char *id);  // "smg1" / "smg2" (before the boot); false: neither
int game_tilts(void);  // the stage has something steered by tilting the controller
// What's running: the scene ("Game" ...), the stage ("EggStarGalaxy", "FileSelect" ...) and the star chosen. False: not known yet
bool game_where(char scene[33], char stage[33], int *scenario);
