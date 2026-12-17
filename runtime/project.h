// Which project this is. SuperNova1 plays Super Mario Galaxy, SuperNova2 Super Mario Galaxy 2: the same code in two repos
// (github.com/gminustwo/SuperNova1 and SuperNova2), this file and the docs apart. The Makefile reads these lines too.
#pragma once
#define PROJECT_NAME "SuperNova1"           // its name, shown to players
#define PROJECT_ID "supernova1"             // in file and folder names: the logs, ~/.local/share/<id>
#define PROJECT_EXE "nova1recomp"           // the program (nova1recomp.exe on Windows)
#define PROJECT_REPO "gminustwo/SuperNova1"  // its releases: the start screen's updates
#define PROJECT_GAME_ID "smg1"              // the game: smg1 (Super Mario Galaxy) or smg2 (Super Mario Galaxy 2)
#define PROJECT_GAME 0                      // the same as an index into the games' tables: 0 smg1, 1 smg2
#define PROJECT_GAME_NAME "Super Mario Galaxy"
#define PROJECT_GAME_VERSIONS "1.2.0 or 1.3.1"  // the versions of it this port plays (runtime/hle/game.c k_builds)
