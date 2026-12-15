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
int gx_bank(void) { uint64_t p = S.sysc ? at(S.sysc + 0x20) : 0; return p ? h(p) : 0; }  // (Galaxy 2: what Banktoad keeps; the system file's chunk, +0x20 -> u16)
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

// ------------------------------------------------------------------ the run: one star's attempt, from entering it
// A run starts as a galaxy's star begins (the stage and its scenario, not a hub) and lasts until the player leaves it;
// dying and going on from a checkpoint is the same run. Counted each game frame: its time, the presses of jump (A, B)
// and spin (X, Y) as the game reads them (input.c), the game's own count of lives lost, the hits Mario takes, the
// power-ups he has had. A star collected - again too - is a clear: Galaxy's per-galaxy record says so
// (GameDataTemporaryInGalaxy::receiveStageResultParam: status 1, the star, and the run's star bits and coins); Galaxy 2
// counts each star's clears in the save.
uint32_t input_presses(int button);  // (runtime/hle/input.c)
static GxRun R;
static bool playable(const char *stage) {
    static const char *const hubs[] = {"AstroGalaxy", "PeachCastleGardenGalaxy", "MarioFaceShipGalaxy", "PeachCastleGalaxy", "FileSelect", "StaffRollGalaxy",
                                       "ChildRoomGalaxy", "EpilogueDemoStage"};
    if (!strstr(stage, "Galaxy") || !strncmp(stage, "WorldMap", 8)) return false;
    for (size_t i = 0; i < sizeof hubs / sizeof *hubs; i++) if (!strcmp(stage, hubs[i])) return false;
    return true;
}
static uint64_t run_record(void) {  // (Galaxy: GameDataTemporaryInGalaxy; Galaxy 2: its counterpart, further down)
    const uint64_t d = at(at(L()->system) + 0x18);
    return ach_game_now() ? at(at(at(at(d) + 0x20) + 0x30) + 0x20) : at(d);
}
static uint64_t playing_result(void) {  // (Galaxy: the scene's ScenePlayingResult, object 0x24: its coins and purple coins)
    const Layout *l = L();
    const uint64_t objs = at(at(at(at(l->system) + 0x48) + l->scene_off) + 0x20);
    return ach_game_now() || !objs ? 0 : at(objs + 0x24 * 8);
}
int gx_run_coins(void) { const uint64_t r = playing_result(); return r ? (int)w(r + 0x14) : 0; }
int gx_run_purple(void) { const uint64_t r = playing_result(); return r ? (int)w(r + 0x18) : 0; }
int gx_run_bits(void) { const uint64_t t = run_record(); return t ? (int)w(t + (ach_game_now() ? 0x54 : 0x44)) : 0; }
static int misses(void) { return gx_value(ach_game_now() ? 24 : 17); }  // (the game's lives lost, ever)
static uint32_t buttons(int a, int b) { return input_presses(a) + input_presses(b); }
static int clears(uint64_t g, int i) {  // (Galaxy 2: a star's clears)
    const uint64_t arr = at(g + 0x10);
    return arr && i < (int)w(g + 0x18) ? h(arr + (uint64_t)i * 16 + 0xA) : 0;
}
const GxRun *gx_run(void) { return R.stage[0] ? &R : NULL; }

void galaxy_track(void) {
    char scene[33], stage[33];
    int n;
    if (!game_where(scene, stage, &n) || strcmp(scene, "Game")) return;
    if (!playable(stage)) { R.stage[0] = 0; return; }
    static int dbg = -1;  // (test) LARECOMP_RUN_LOG=1: the run's counts every second
    if (dbg < 0) dbg = getenv("LARECOMP_RUN_LOG") != NULL;
    if (strcmp(R.stage, stage) || R.scenario != n) {
        memset(&R, 0, sizeof R);
        snprintf(R.stage, sizeof R.stage, "%s", stage);
        R.scenario = n, R.miss0 = misses(), R.last_health = -1, R.last_mode = -1;
        R.jump0 = buttons(0, 1), R.spin0 = buttons(2, 3), R.crouch0 = input_presses(8);
        const uint64_t t = run_record();
        R.last_status = t && !ach_game_now() ? (int)w(t + 0x0C) : 0;
        if (ach_game_now()) {
            find_save();
            const uint64_t g = galaxy(stage);
            for (int i = 0; i < 16 && g; i++) R.clears0[i] = clears(g, i);
        }
        LOG("[achievement] a run: %s, star %d\n", stage, n);
    }
    R.frames++;
    {   // (test: LARECOMP_ACH_PROBE, ach_probe.c)
        void ach_probe(uint32_t frame, const uint64_t *roots, int nroots);
        const Layout *l = L();
        const uint64_t sys = at(l->system), ctl = at(sys + 0x48), scene = at(ctl + l->scene_off);
        const uint64_t roots[] = {sys, ctl, scene, at(scene + 0x20), run_record(), gx_mario()};
        ach_probe(R.frames, roots, 6);
    }
    {   // (test) LARECOMP_ACH_FLOATS=<offset>:<count>: Mario's floats there, every second of a run
        static int off = -2, cnt;
        if (off == -2) {
            const char *e = getenv("LARECOMP_ACH_FLOATS");
            if (!e || sscanf(e, "%i:%i", &off, &cnt) != 2) off = -1;
        }
        const uint64_t m = gx_mario();
        if (off >= 0 && m && R.frames % 60 == 0) {
            char line[1200];
            int k = 0;
            for (int i = 0; i < cnt && k < 1150; i++) k += snprintf(line + k, sizeof line - (size_t)k, " %x:%.1f", off + i * 4, *(const float *)(uintptr_t)(m + (uint64_t)(off + i * 4)));
            LOG("[ach-floats] %u%s\n", R.frames, line);
        }
    }
    R.jumps = (int)(buttons(0, 1) - R.jump0), R.spins = (int)(buttons(2, 3) - R.spin0), R.crouches = (int)(input_presses(8) - R.crouch0);
    find_save();
    R.deaths = misses() - R.miss0;
    const int hp = gx_health(), mode = gx_mode();
    if (hp >= 0) {
        if (R.last_health > 0 && hp < R.last_health) R.hits++;
        R.last_health = hp;
    }
    if (mode >= 0 && mode < 32) {
        if (mode != R.last_mode) R.entered[mode]++;
        R.modes |= 1u << mode, R.last_mode = mode;
    }
    const int coins = gx_run_coins(), bits = gx_run_bits(), purple = gx_run_purple();
    if (coins > R.most_coins) R.most_coins = coins;
    if (bits > R.most_bits) R.most_bits = bits;
    if (purple > R.most_purple) R.most_purple = purple;
    if (dbg && R.frames % 60 == 0)
        LOG("[run] %s %d: %u frames, jumps %d spins %d crouches %d, deaths %d hits %d, modes %#x, coins %d bits %d purple %d, health %d\n", R.stage, R.scenario, R.frames,
            R.jumps, R.spins, R.crouches, R.deaths, R.hits, R.modes, coins, bits, purple, hp);
    // a star collected: a clear
    int star = 0, clear_bits = bits, clear_coins = coins;
    if (!ach_game_now()) {
        const uint64_t t = run_record();
        const int st = t ? (int)w(t + 0x0C) : 0;
        if (st == 1 && R.last_status != 1 && t) star = (int16_t)h(t + 0x10), clear_bits = (int)w(t + 0x44), clear_coins = (int)w(t + 0x4C);
        R.last_status = st;
    } else {
        const uint64_t g = galaxy(stage);
        for (int i = 0; i < 16 && g && !star; i++) {
            const int c = clears(g, i);
            if (c > R.clears0[i]) star = i + 1;
            R.clears0[i] = c;
        }
    }
    if (star > 0) {
        GxClear c = {.star = star, .frames = R.frames, .jumps = R.jumps, .spins = R.spins, .deaths = R.deaths, .hits = R.hits, .modes = R.modes,
                     .mode = mode, .health = hp, .bits = clear_bits, .coins = clear_coins, .purple = R.most_purple};
        snprintf(c.galaxy, sizeof c.galaxy, "%s", stage);
        memcpy(c.entered, R.entered, sizeof c.entered);
        LOG("[achievement] a clear: %s star %d, %.1f s, jumps %d spins %d deaths %d hits %d, modes %#x (now %d), health %d, star bits %d coins %d purple %d\n", stage, star,
            R.frames / 60.0, R.jumps, R.spins, R.deaths, R.hits, R.modes, mode, hp, clear_bits, clear_coins, R.most_purple);
        ach_on_clear(&c);
    }
}
