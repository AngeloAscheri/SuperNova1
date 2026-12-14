// Cheats (the menu's Cheats page): asked by the game's code where it takes something away (tools/patches.py CHEATS)
#include "../hle.h"
#include "../settings.h"

uint32_t rt_cheat(uint32_t which) {
    switch (which) {
    case 0: return g_settings.cheat_health;
    case 1: return g_settings.cheat_lives;
    case 2: return g_settings.cheat_star_bits;
    default: return 0;
    }
}
