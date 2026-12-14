// What the runtime knows about the game being played, and its hooks into the game's code. Two games: Super Mario Galaxy
// and Super Mario Galaxy 2, each its own program (main) over the same SDK, so every address here is per game.
#include <stdlib.h>
#include <string.h>

#include "../hle.h"
#include "../settings.h"
#include "../glyphs.h"
#include "game.h"
#include "pointer.h"

static const GameInfo k_games[] = {
    {"smg1", "Super Mario Galaxy", 0x010099C022B96000ull, "0b4724e22d51a00b"},
    {"smg2", "Super Mario Galaxy 2", 0x0100FD8022DAA000ull, "c3225b609ad4f3ba"},
};
static int g_game;

const GameInfo *game_info(void) { return &k_games[g_game]; }
bool game_select(const char *id) {
    for (int i = 0; i < (int)(sizeof k_games / sizeof k_games[0]); i++)
        if (id && !strcmp(id, k_games[i].id)) { g_game = i; return true; }
    return false;
}

void game_hooks_init(void) {  // (each boot, after dispatch_init)
    extern void motion_hooks_init(void);  // runtime/hle/motion.c
    motion_hooks_init();
    pointer_hooks_init();
}

// ---- where the player is: not known yet
const char *game_level_name(void) { return "?"; }
bool game_place(char *region, size_t rcap, char *chapter, size_t ccap) {
    if (rcap) region[0] = 0;
    if (ccap) chapter[0] = 0;
    return false;
}
bool game_presence(char *out, size_t cap) {
    if (cap) out[0] = 0;
    return false;
}
bool game_in_play(void) { return false; }
bool game_played_recently(uint64_t frames) { (void)frames; return false; }
uint64_t game_screens_seen_ns(void) { return 0; }
void game_gui_screen(int *now, int *before) { *now = *before = 0; }
bool game_message_screen(void) { return false; }
bool game_map_screen(void) { return false; }
uint64_t game_player(void) { return 0; }

// ---- timing: the game runs at the console's 60 FPS
int game_frame_rate(void) { return 60; }
uint64_t game_ticks_total(void) { extern uint64_t renderer_present_count(void); return renderer_present_count(); }
uint64_t game_sim_ns(void) { return game_ticks_total() * 16666667ull; }
uint64_t game_update_busy_ns(void) { return 0; }

// ---- changes to the game: none yet
int rt_mod(int id) { (void)id; return 0; }
int rt_known_patch(uint64_t addr, uint32_t word) { (void)addr, (void)word; return 0; }
int rt_file_changes(const char *path, const RtWordChange **out) { (void)path; *out = NULL; return 0; }
int rt_skip_cinematics(void) { return 0; }
bool widescreen_allowed(void) { return false; }

// ---- button prompts (runtime/glyphs.h): the game's own icons until Galaxy's are found; what's being played with is
// still noted (rumble follows it)
const char *const g_icons_names[ICONS_COUNT] = {"auto", "switch", "xbox", "playstation", "keyboard", "wii", "gamecube"};
static _Atomic int g_last_device = -1;
void glyphs_note_device(int dev) { g_last_device = dev; }
int glyphs_last_device(void) { return g_last_device; }
void glyphs_frame(void) {}

// ---- what the siblings' cutscene skipping hooks into (none here yet)
bool skip_input(uint64_t *buttons) { (void)buttons; return false; }
bool skip_fast(void) { return false; }
bool skip_muted(void) { return false; }
_Atomic uint64_t g_romfs_read_ms;  // (services/fs.c: the last file read's time)

int g_start_screen;  // the start screen is up: nothing of the game is loaded
void playlog_crash_note(void) { LOG("[crash] playing %s\n", game_info()->name); }
