// The Wii game's memory as the RetroAchievements sets read it, answered from the Switch game (runtime/hle/ach_wii.c)
#pragma once
#include <stdbool.h>
#include <stdint.h>

void ach_wii_frame(void);  // a new game frame: what's read is read again
// rcheevos' memory read: num_bytes of the Wii memory at that address into buffer, in its order (big-endian values)
uint32_t ach_wii_read(uint32_t address, uint8_t *buffer, uint32_t num_bytes, void *ud);
int ach_wii_unmapped(void);  // reads of nothing mapped so far (each kind and offset logged once)
