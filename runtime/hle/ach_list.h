// The two games' achievements and what each asks (runtime/hle/ach_list.c), for runtime/hle/achievements.c
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "../achievements.h"

typedef struct {
    AchInfo info;
    int kind;       // what it asks (ach_list.c K_*)
    const char *s;  // a galaxy's or a flag's name
    int n, n2;
} Ach;

const Ach *ach_list(int g, int *n);
bool ach_list_is_ra(int g, int i);  // run by the set's own conditions (runtime/hle/ach_ra.c)
const char *ach_list_group(int g, int group);  // NULL past the last
// whether it's met now, and its count when it has one (need 0: none)
bool ach_list_met(int g, const Ach *a, int *have, int *need);

void ach_award(int g, int i, const char *why);  // (runtime/hle/achievements.c)
void ach_award_id(const char *id, const char *why);  // ... one of the game played's, by its id

// What's read of the game (runtime/hle/galaxy.c)
bool galaxy_look(uint64_t *file);  // the game's in a file: which (a new one: a new starting point)
void galaxy_track(void);           // each frame: the run's own counts
void ach_ra_frame(void);           // each frame: the ones run as the set writes them (runtime/hle/ach_ra.c)
void ach_ra_reset(void);           // another file: their counts start again
