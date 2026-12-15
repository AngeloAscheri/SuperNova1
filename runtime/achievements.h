// Achievements: RetroAchievements' sets for the Wii games (Super Mario Galaxy, game 189; Super Mario Galaxy 2, game
// 190), each achievement in our own words, earned as it happens in play (runtime/hle/achievements.c, the lists in
// runtime/hle/ach_list.c, what they read of the game in runtime/hle/galaxy.c) and kept per game in
// achievements-<game>.txt in the data folder, apart from the game's saves. The menu's Achievements page and the popup
// when one is earned: runtime/ui/achievements_ui.mm. Sent to the player's RetroAchievements account when logged in:
// runtime/retroach.c.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { ACH_GAMES = 2 };  // 0 Super Mario Galaxy, 1 Super Mario Galaxy 2 (game_info()'s order)

typedef struct {
    const char *id;     // kept in the file: never changed once released
    const char *title, *desc;
    int group;          // (ach_group_name)
    int points;         // the set's points for it
    uint32_t ra;        // its achievement in RetroAchievements' set (0: none)
} AchInfo;

int ach_game_now(void);                       // the game being played, or the start screen's: 0 or 1
uint32_t ach_ra_game(int game);               // its set in RetroAchievements: 189, 190
int ach_count(int game);
const AchInfo *ach_info(int game, int i);
const char *ach_group_name(int game, int group);
int ach_group_count(int game);
// when it was earned (Unix time), or 0
int64_t ach_earned(int game, int i);
// how far along a counted one is, from the latest look in play: false when it has no count or none is known yet
bool ach_progress(int game, int i, int *have, int *need);
// achievements-<game>.txt couldn't be read or written (the page says so)
bool ach_file_error(int game);
// the next one earned since the last call, for the popup (-1: none); in the game being played
int ach_next_popup(void);

// From the game (runtime/hle/game.c game_note_place, the game's thread): each presented frame
void achievements_frame(void);

#ifdef __cplusplus
}
#endif
