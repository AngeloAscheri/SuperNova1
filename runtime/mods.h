// Mods (runtime/mods.c): a folder each in mods/smg1 or mods/smg2, as made for the Switch or an emulator
#pragma once
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MODS_MAX 128
typedef struct {
    int game;          // 0: Super Mario Galaxy, 1: Super Mario Galaxy 2
    char name[256];    // the folder's name
    char romfs[1100];  // its game files' folder ("": none)
    bool on;
    int files;         // how many
    int textures;      // its Dolphin texture pack's PNGs (tex1_*.png, anywhere in it: runtime/vk/texpack.c)
} ModInfo;

void mods_scan(void);                 // what's in the folders now: at the start, and as the menu's Mods page opens
int mods_count(void);                 // in priority order, the highest first
bool mods_info(int i, ModInfo *out);  // a copy
void mods_set_on(int i, bool on);     // (into the settings; saved with them)
void mods_move(int i, int by);        // up (-1) or down (1) among its game's
// the game files' folders of the mods that are on for the game being played, the highest first, with their names
int mods_romfs_roots(char (*root)[1100], char (*name)[256], int max);
// ... and the folders of those with a Dolphin texture pack in them, the highest first
int mods_texture_roots(char (*root)[1100], int max);

#ifdef __cplusplus
}
#endif
