// The Star Pointer moved with a stick (runtime/hle/pointer.c).
#pragma once
#include <stdbool.h>

void pointer_hooks_init(void);
// runtime/hle/input.c, each controller read: the left stick (-1..1, y up) while R is held, else 0, 0
void pointer_stick(float x, float y);
