// What the achievements read of the game (runtime/hle/achievements.c, ach_list.c): the file being played - its stars,
// event flags and values, lives and counts - and Mario as he is now (his power-up, his health). Nothing is changed.
//
// The file: the game system (game.c's k_system) -> its sequence director (+0x18) -> the save data sequence (+0x10) ->
// the user file being played (+0x18) -> its game data holder (+0): the decompilations' GameDataHolder, laid out as
// there (ARM64 pointers): +0x00 the event flags (Galaxy: GameEventFlagChecker, its storage at +8; Galaxy 2: the
// storage itself), +0x08 the event values (GameEventValueChecker), +0x10 the player's status (GameDataPlayerStatus),
// +0x18 every galaxy's record (GameDataAllGalaxyStorage). Each is a save chunk (BinaryDataChunkBase) and is checked by
// its class's table (vtable), found through getSignature's four letters ('FLG1', 'VLE1', 'PLAY', 'GALA').
//
// A galaxy's record (GameDataSomeGalaxyStorage), its name at +0:
// - Galaxy: +0x08 the stars it has (s32), +0x0C a bit per star owned (scenario n: bit n-1), +0x0D a bit per star
//   visited, +0x10 the most coins per star (u16 [8])
// - Galaxy 2: +0x08 its stars, +0x09 its state, +0x0A flags; +0x10 an array of its stars (count s32 at +0x18), 16
//   bytes each: +0 misses (u8), +4 the best time (u32, frames), +8 flags, +0xA clears, +0xC misses, +0xE seconds played
//   (the save code's own names: mMissNum, mBestTime, mFlag ...)
//
// Mario: the scene (scene controller +0xc8 / +0x148) -> its object holder (+0x20) -> the Mario holder (Galaxy: object
// 0x14, Galaxy 2: 0x15) -> MarioActor (+0x18 / +0x20); his power-up (mPlayerMode, u16) at +0x57c / +0x8d8, his health
// at +0x528 / +0x890 and its most (3, or 6 with a Life Mushroom) at +0x588 / +0x2fc - as the game's own
// isPlayerElementMode* and decLife read them.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../hle.h"
#include "ach_list.h"
#include "galaxy.h"
#include "game.h"

typedef struct {
    uint64_t system;                        // the game system's pointer (game.c's k_system)
    uint64_t flg1, vle1, play, gala, sysc;  // the save chunks' class tables
    uint32_t scene_off, objs, mario_off;    // scene controller -> scene, the Mario holder's object number, -> MarioActor
    uint32_t mode, health, max_health;      // MarioActor's
} Layout;
static const Layout k_layout[2] = {
    {MAIN_BASE + 0xaa455178ull, MAIN_BASE + 0x7fcd88, MAIN_BASE + 0x7fcdc0, MAIN_BASE + 0x7fcf88, MAIN_BASE + 0x7fcd50,
     MAIN_BASE + 0x806ba0, 0xc8, 0x14, 0x18, 0x57c, 0x528, 0x588},
    {MAIN_BASE + 0x98a80178ull, MAIN_BASE + 0x903248, MAIN_BASE + 0x903280, MAIN_BASE + 0x903530, MAIN_BASE + 0x9034f8,
     MAIN_BASE + 0x905038, 0x148, 0x15, 0x20, 0x8d8, 0x890, 0x2fc},
};
static const Layout *L(void) { return &k_layout[ach_game_now()]; }

static bool guest(uint64_t a) { return a >= GUEST_LO && a < GUEST_HI - 0x100 && !(a & 7); }
static uint64_t q(uint64_t a) { return *(const uint64_t *)(uintptr_t)a; }
static uint32_t w(uint64_t a) { return *(const uint32_t *)(uintptr_t)a; }
static uint16_t h(uint64_t a) { return *(const uint16_t *)(uintptr_t)a; }
static uint8_t b(uint64_t a) { return *(const uint8_t *)(uintptr_t)a; }
static uint64_t at(uint64_t a) { return guest(a) ? q(a) : 0; }  // a pointer read through, 0 when it isn't one

// ------------------------------------------------------------------ the file
static struct {
    uint64_t holder, flags, values, play, gala, sysc;
    uint32_t nflags, nvalues;
} S;

static bool find_save(void) {
    const Layout *l = L();
    memset(&S, 0, sizeof S);
    uint64_t seq = at(at(at(l->system) + 0x18) + 0x10);
    uint64_t file = at(seq + 0x18), hold = at(file);
    if (!guest(hold)) return false;
    uint64_t fl = at(hold), vl = at(hold + 8), pl = at(hold + 0x10), ga = at(hold + 0x18);
    if (guest(fl) && q(fl) != l->flg1) fl = at(fl + 8);  // (Galaxy: through its checker)
    if (!guest(fl) || q(fl) != l->flg1 || !guest(vl) || q(vl) != l->vle1 || !guest(pl) || q(pl) != l->play ||
        !guest(ga) || q(ga) != l->gala)
        return false;
    uint64_t bits = at(fl + 8);  // (a BitArray: its bytes, how many)
    if (!guest(bits) || !guest(q(bits) & ~7ull)) return false;
    S.holder = hold, S.play = pl, S.gala = ga;
    S.flags = q(bits), S.nflags = w(bits + 8);
    S.values = at(vl + 8), S.nvalues = w(vl + 0x10);
    // (Galaxy 2's Banktoad: the system file's, shared by the three files)
    uint64_t sys = at(seq + 0x10);
    for (int i = 0; i < 16 && guest(sys); i++) {
        uint64_t c = at(sys + (uint64_t)i * 8);
        if (guest(c) && q(c) == l->sysc) { S.sysc = c; break; }
    }
    return S.flags && S.values && S.nflags < 4096 && S.nvalues < 1024;
}

bool galaxy_look(uint64_t *file) {
    *file = 0;
    char scene[33], stage[33];
    int n;
    // (in a galaxy or the hub: not the title or the file menu, where the file shown isn't the one played yet)
    if (!game_where(scene, stage, &n) || strcmp(scene, "Game") || !strstr(stage, "Galaxy")) return false;
    if (!find_save()) return false;
    *file = S.holder ^ (ach_game_now() ? 0 : (uint64_t)b(S.holder + 0x48) << 56);  // (Galaxy: Mario's or Luigi's)
    galaxy_dump();
    return true;
}

bool gx_flag(int i) { return S.flags && i >= 0 && (uint32_t)i < S.nflags && (b(S.flags + (uint64_t)(i >> 3)) >> (i & 7) & 1); }
int gx_value(int i) { return S.values && i >= 0 && (uint32_t)i < S.nvalues ? h(S.values + (uint64_t)i * 2) : 0; }
int gx_play_u8(unsigned off) { return S.play ? b(S.play + off) : 0; }
int gx_play_u16(unsigned off) { return S.play ? h(S.play + off) : 0; }
int gx_bank(void) { uint64_t p = S.sysc ? at(S.sysc + 0x20) : 0; return p ? h(p) : 0; }  // (Galaxy 2)
bool gx_luigi_file(void) { return !ach_game_now() && S.holder && b(S.holder + 0x48) == 'l'; }  // ("luigi1": Galaxy's Luigi)

static uint64_t galaxy(const char *name) {
    if (!S.gala) return 0;
    uint64_t arr = at(S.gala + 8);
    int n = (int)w(S.gala + 0x18);
    for (int i = 0; i < n && i < 128 && arr; i++) {
        uint64_t g = at(arr + (uint64_t)i * 8), nm = g ? at(g) : 0;
        if (nm && !strcmp((const char *)(uintptr_t)nm, name)) return g;
    }
    return 0;
}
// Galaxy 2's star entries: what a star's flags hold (bit 0: the star; galaxy_dump shows them)
#define G2_STAR 1
int gx_stars(const char *name) {
    uint64_t g = galaxy(name);
    if (!g) return 0;
    if (!ach_game_now()) return b(g + 0xC);
    uint64_t arr = at(g + 0x10);
    int n = (int)w(g + 0x18), m = 0;
    for (int i = 0; i < n && i < 16 && arr; i++)
        if (b(arr + (uint64_t)i * 16 + 8) & G2_STAR) m |= 1 << i;
    return m;
}
int gx_star_flags(const char *name, int scenario) {  // (Galaxy 2: a star's flags)
    uint64_t g = ach_game_now() ? galaxy(name) : 0, arr = g ? at(g + 0x10) : 0;
    return arr && scenario >= 1 && scenario <= (int)w(g + 0x18) ? b(arr + (uint64_t)(scenario - 1) * 16 + 8) : 0;
}
uint32_t gx_best_time(const char *name, int scenario) {  // (Galaxy 2: frames, 0 none)
    uint64_t g = ach_game_now() ? galaxy(name) : 0, arr = g ? at(g + 0x10) : 0;
    return arr && scenario >= 1 && scenario <= (int)w(g + 0x18) ? w(arr + (uint64_t)(scenario - 1) * 16 + 4) : 0;
}
int gx_galaxy_flags(const char *name) { uint64_t g = galaxy(name); return g ? b(g + (ach_game_now() ? 0xA : 0xD)) : 0; }

// (test) LARECOMP_ACH_DUMP=1: the file's records, logged once per file
void galaxy_dump(void) {
    static uint64_t was;
    if (!getenv("LARECOMP_ACH_DUMP") || was == S.holder) return;
    was = S.holder;
    LOG("[ach-dump] holder %llx: %u flags, %u values\n", (unsigned long long)S.holder, S.nflags, S.nvalues);
    char line[700];
    int k = 0;
    for (uint32_t i = 0; i < S.nflags && k < 680; i++) k += snprintf(line + k, sizeof line - (size_t)k, "%d", gx_flag((int)i));
    LOG("[ach-dump] flags %s\n", line);
    k = 0;
    for (uint32_t i = 0; i < S.nvalues && k < 600; i++) k += snprintf(line + k, sizeof line - (size_t)k, " %d", gx_value((int)i));
    LOG("[ach-dump] values%s\n", line);
    k = 0;
    for (int i = 0; i < 0x40 && S.play; i++) k += snprintf(line + k, sizeof line - (size_t)k, "%02x", b(S.play + (uint64_t)i));
    LOG("[ach-dump] play %s bank %d\n", line, gx_bank());
    uint64_t arr = at(S.gala + 8);
    for (int i = 0; i < (int)w(S.gala + 0x18) && i < 128 && arr; i++) {
        uint64_t g = at(arr + (uint64_t)i * 8), nm = g ? at(g) : 0;
        if (!nm) continue;
        k = snprintf(line, sizeof line, "%s:", (const char *)(uintptr_t)nm);
        for (int j = 8; j < 0x20; j++) k += snprintf(line + k, sizeof line - (size_t)k, "%s%02x", j % 4 ? "" : " ", b(g + (uint64_t)j));
        if (ach_game_now()) {
            uint64_t sa = at(g + 0x10);
            for (int s = 0; s < (int)w(g + 0x18) && s < 12 && sa && k < 600; s++)
                k += snprintf(line + k, sizeof line - (size_t)k, " | %d: miss %d time %u flag %02x", s + 1, b(sa + (uint64_t)s * 16),
                              w(sa + (uint64_t)s * 16 + 4), b(sa + (uint64_t)s * 16 + 8));
        }
        LOG("[ach-dump] %s\n", line);
    }
}

// ------------------------------------------------------------------ Mario
uint64_t gx_mario(void) {
    const Layout *l = L();
    uint64_t ctl = at(at(l->system) + 0x48), scene = at(ctl + l->scene_off), objs = at(scene + 0x20);
    uint64_t holder = at(objs + (uint64_t)l->objs * 8);
    return at(holder + l->mario_off);
}
int gx_mode(void) { uint64_t m = gx_mario(); return m ? h(m + L()->mode) : -1; }
int gx_health(void) { uint64_t m = gx_mario(); return m ? (int)w(m + L()->health) : -1; }
int gx_max_health(void) { uint64_t m = gx_mario(); return m ? (int)w(m + L()->max_health) : -1; }

void galaxy_track(void) {}
