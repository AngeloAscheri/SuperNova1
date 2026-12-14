// Fast-forward, and skipping cutscenes.
//
// Fast-forward (held: F4, or Back and the right trigger): the game runs g_settings.fast_forward times as fast - its
// pictures and the console's 60 Hz signal it waits for (hle/vi.c) come that much sooner. The sound plays on as it is.
//
// Skipping: Start (Plus) in a cutscene. The first game's movies have a way to be skipped (MoviePlayingSequence::trySkip),
// for one of them, once it was seen: it's open for all (tools/patches.py SKIP), and A does it too. Scenes the game plays
// itself are run to their end out of sight, as fast as they go: without drawing their 3D, the picture black, silent, A
// pressed for what's said. So everything they set is set, as if they had been watched.
#include <stdatomic.h>
#include <string.h>

#include "../hle.h"
#include "../input_bind.h"
#include "../settings.h"
#include "game.h"
#include "skip.h"

uint64_t renderer_present_count(void);
#define PLUS (1ull << BIND_PLUS)
#define A (1ull << BIND_A)

static _Atomic bool held;       // fast-forward's key or buttons
static _Atomic bool skipping;   // a scene runs to its end
static _Atomic bool skip_now;   // asked for: the movie's
static _Atomic uint64_t movie_at, movie_from, hint_at;
void speed_hold(bool on) { held = on; }
bool skip_running(void) { return skipping; }
int game_speed(void) { return skipping ? 0 : held ? g_settings.fast_forward : 1; }

// ---- is there one. The game's DemoDirector says: noted as each scene of the game makes its own
static const struct { const char *game; uint32_t active, name; } k_director[] = {{"smg1", 0x14, 0x58}, {"smg2", 0x1a, 0x60}};
static _Atomic uint64_t director;
static uint64_t director_table;  // (its virtual table: the memory is something else's once the scene is gone)
void rt_demo_director(uint64_t d) { director_table = LD64(d), director = d; }
static bool scene_plays(const char **name) {
    const uint64_t d = director;
    if (!d || LD64(d) != director_table) return false;
    for (size_t i = 0; i < sizeof k_director / sizeof *k_director; i++) {
        if (strcmp(k_director[i].game, game_info()->id)) continue;
        const uint64_t n = LD64(d + k_director[i].name);
        if (name) *name = n > GUEST_LO && n < GUEST_HI ? (const char *)(uintptr_t)n : "?";
        return LD8(d + k_director[i].active) == 1;
    }
    return false;
}
uint32_t rt_no_3d(void) { return skipping; }  // GameScene::draw
uint32_t rt_skip_movie(void) {  // MoviePlayingSequence::trySkip, each frame of a movie
    const uint64_t f = renderer_present_count();
    if (f - movie_at > 2) movie_from = f, skip_now = false;
    movie_at = f;
    return atomic_exchange(&skip_now, false);
}
static bool movie_plays(void) { return movie_from && renderer_present_count() - movie_at <= 2; }

// ---- each frame
static uint64_t scene_from, scene_last, skip_from;
static bool talk;  // the scene is a conversation: A goes on, and it may ask something
void skip_frame(void) {
    const uint64_t f = renderer_present_count();
    const char *name = "";
    if (scene_plays(&name)) {
        if (f - scene_last > 1) scene_from = f, talk = !strcmp(name, "会話"), LOG("[state] a scene: %.80s\n", name);
        scene_last = f;
    } else if (skipping && f - scene_last > 4) {
        skipping = false;
        LOG("[skip] over after %llu frames\n", (unsigned long long)(f - skip_from));
    }
    if (skipping && f - skip_from > 10800) skipping = false, LOG("[skip] given up: the scene goes on\n");  // (three minutes of it)
}
bool skip_hint(void) { return hint_at && renderer_present_count() - hint_at < 150 && (movie_plays() || (scene_plays(NULL) && !talk)); }
// The buttons the game is about to get; what's this file's isn't its
uint64_t skip_input(uint64_t b) {
    static uint64_t was;
    static uint32_t reads;
    const uint64_t f = renderer_present_count(), pressed = b & ~was;
    was = b;
    if (skipping) return ++reads % 8 < 3 ? A : 0;
    const bool movie = movie_plays(), scene = scene_from && f - scene_last <= 1 && !talk;
    if (!movie && !scene) return b;
    if (movie && ((pressed & PLUS) || ((pressed & A) && f - movie_from > 120))) {  // (not an A meant for what came before)
        skip_now = true;
        LOG("[skip] the movie\n");
    } else if (scene && (pressed & PLUS) && f - scene_from > 10) {
        skipping = true, skip_from = f;
        LOG("[skip] the scene\n");
    } else if (pressed) hint_at = f;
    return b & ~PLUS;
}
