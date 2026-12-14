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

// ---- where the player is. The GameSystem's scene controller keeps what's running: the scene ("Logo", "Title", "Game"
// ...), the stage as its files are named ("FileSelect", "EggStarGalaxy" ...) and the scenario (the star chosen)
static const struct { const char *game; uint64_t system; int name; } k_system[] = {  // (name: how long one is)
    {"smg1", MAIN_BASE + 0xaa455178ull, 0x20}, {"smg2", MAIN_BASE + 0x98a80178ull, 0x40}};
static bool name_at(uint64_t a, char out[33]) {
    for (int i = 0; i < 32; i++) {
        char ch = *(const char *)(uintptr_t)(a + (uint64_t)i);
        out[i] = ch;
        if (!ch) return i > 0;
        if (ch < 0x20 || ch > 0x7E) return false;
    }
    return false;
}
bool game_where(char scene[33], char stage[33], int *scenario) {
    scene[0] = stage[0] = 0, *scenario = 0;
    for (size_t i = 0; i < sizeof k_system / sizeof k_system[0]; i++) {
        if (strcmp(k_system[i].game, game_info()->id)) continue;
        uint64_t sys = *(const uint64_t *)(uintptr_t)k_system[i].system;
        if (sys < GUEST_LO || sys > GUEST_HI - 0x100) return false;
        uint64_t ctl = *(const uint64_t *)(uintptr_t)(sys + 0x48);
        if (ctl < GUEST_LO || ctl > GUEST_HI - 0x100) return false;
        if (!name_at(ctl, scene)) return false;
        if (!name_at(ctl + (uint64_t)k_system[i].name, stage)) stage[0] = 0;
        *scenario = *(const int *)(uintptr_t)(ctl + (uint64_t)k_system[i].name * 2);
        return true;
    }
    return false;
}
// (test) LARECOMP_WARP=<stage>:<star>: that galaxy in place of the first one the game goes to from a file. What's next
// stands behind what's running in the scene controller for some frames, as it's about to be loaded
static void warp(void) {
    static int state;  // 0: not read yet, 1: waiting, 2: done or none
    static char to[40];
    static int star = 1;
    if (!state) {
        const char *e = getenv("LARECOMP_WARP");
        state = e && sscanf(e, "%39[^:]:%d", to, &star) >= 1 ? 1 : 2;
    }
    if (state != 1) return;
    for (size_t i = 0; i < sizeof k_system / sizeof k_system[0]; i++) {
        if (strcmp(k_system[i].game, game_info()->id)) continue;
        uint64_t sys = *(const uint64_t *)(uintptr_t)k_system[i].system, ctl = sys > GUEST_LO && sys < GUEST_HI - 0x100 ? *(const uint64_t *)(uintptr_t)(sys + 0x48) : 0;
        if (ctl < GUEST_LO || ctl > GUEST_HI - 0x400) return;
        const uint64_t len = (uint64_t)k_system[i].name;
        for (uint64_t o = len * 2; o < 0x200; o += 8) {
            char s[33];
            if (!name_at(ctl + o, s) || strlen(s) < 8 || strcmp(s + strlen(s) - 6, "Galaxy")) continue;
            LOG("[state] warp: %s (next, at +%llx, star %d) -> %s star %d\n", s, (unsigned long long)o, *(int *)(uintptr_t)(ctl + o + len), to, star);
            snprintf((char *)(uintptr_t)(ctl + o), len, "%s", to);
            ((int *)(uintptr_t)(ctl + o + len))[0] = star;
            ((int *)(uintptr_t)(ctl + o + len))[1] = star;
            state = 2;
            return;
        }
    }
}
// (tools/patches.py: the storybook a new file starts with is only in the castle's garden)
uint32_t rt_no_prologue(void) { return getenv("LARECOMP_WARP") != NULL; }
void game_note_place(void) {  // (each presented frame: the log says where the player goes)
    static char was[80];
    char scene[33], stage[33], now[80];
    int n;
    warp();
    if (!game_where(scene, stage, &n)) return;
    snprintf(now, sizeof now, "%s%s%s", scene, stage[0] ? ", " : "", stage);
    if (n > 0 && n < 20) snprintf(now + strlen(now), sizeof now - strlen(now), ", star %d", n);
    if (!strcmp(now, was)) return;
    snprintf(was, sizeof was, "%s", now);
    LOG("[state] %s\n", now);
}
const char *game_level_name(void);
// Whether the stage has a glider, steered by tilting the controller (motion.c; star balls and rays are known by their code)
int game_tilts(void) {
    static const char *const stages[] = {
        "JungleGliderGalaxy", "ChallengeGliderGalaxy"};
    const char *at = game_level_name();
    for (size_t i = 0; i < sizeof stages / sizeof stages[0]; i++) if (!strcmp(at, stages[i])) return 1;
    return 0;
}
const char *game_level_name(void) {
    static _Thread_local char stage[33];
    char scene[33];
    int n;
    return game_where(scene, stage, &n) && stage[0] ? stage : "?";
}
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
