// Yoshi's aim (Super Mario Galaxy 2; the menu's Controls page): what Yoshi's tongue can grab counts as pointed at when
// the Star Pointer is near it, not only when it's on it - the one nearest the pointer, one at a time.
//
// Each frame, all the game's lickable things (fruit, enemies, the flowers he swings from, the ones he pulls) ask whether
// the pointer is on them: YoshiFunction's tryYoshiEat, Lick, Capture, Pull and Projectile, which go on to tell Yoshi
// when it is. The question ends in StarPointerTarget::isPointing(pointer, size, leeway): is the pointer within the
// thing's size on the screen, plus a leeway (screen units, 456 to the picture's height). tools/patches.py YOSHI_AIM marks
// the five, and hands the question to rt_yoshi_aim_point while one of them asks: it measures how much more leeway each
// thing would need, and the nearest of last frame's (within the setting's reach) is pointed at this frame.
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../hle.h"
#include "../settings.h"

uint64_t renderer_present_count(void);

#define IS_POINTING (MAIN_BASE + 0x25b684)  // StarPointerTarget::isPointing (Super Mario Galaxy 2 v1.2.0)
#define MAX_THINGS 64

static __thread uint64_t asking;  // the YoshiLockOnTarget whose question this is (the game's thread), else 0

void rt_yoshi_aim_in(uint64_t target) { asking = target; }

// The reach: how much more leeway than the game's own a thing may need and still count
static float reach(void) {
    switch (g_settings.yoshi_aim) {
    case YOSHI_AIM_LIGHT: return 56;   // an eighth of the picture's height
    case YOSHI_AIM_STRONG: return 150; // a third
    default: return 0;
    }
}

static uint32_t f2u(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
static float u2f(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }

// The game's answer with this leeway
static bool pointing(Cpu *c, uint64_t thing, uint64_t at, uint32_t size, float leeway) {
    c->x[0] = thing, c->x[1] = at;
    c->v[0] = size, c->v[1] = f2u(leeway);
    guest_call(c, IS_POINTING);
    return c->x[0] & 1;
}

// The things that asked lately, with the leeway each needed: some ask only every other frame, or every few
static struct { uint64_t thing, frame; float need; } seen[MAX_THINGS];
static int n_seen;
static uint64_t chosen_frame, chosen;  // the one pointed at now (the nearest of those that asked in the last frames)
#define KEPT 4                         // frames a thing's last answer counts

static int log_on = -1;  // (test) LARECOMP_LOG_YOSHI_AIM=1: the things in reach and the one chosen, as that changes; 2, 3: more

// The nearest, kept as long as nothing is clearly nearer (no flicker between two about as near)
static void choose(uint64_t frame) {
    uint64_t best = 0, kept = 0;
    float best_need = INFINITY, kept_need = INFINITY;
    int n = 0;
    for (int i = 0; i < n_seen; i++) {
        if (seen[i].frame + KEPT < frame) continue;  // (gone, or no longer asking)
        seen[n++] = seen[i];
        if (seen[i].need < best_need) best = seen[i].thing, best_need = seen[i].need;
        if (seen[i].thing == chosen) kept = chosen, kept_need = seen[i].need;
    }
    n_seen = n;
    const uint64_t was = chosen;
    chosen = kept && kept_need <= best_need + reach() * 0.15f ? kept : best;
    if (log_on && chosen != was) {
        char list[400] = "";
        for (int i = 0, k = 0; i < n_seen && k + 24 < (int)sizeof list; i++)
            k += snprintf(list + k, sizeof list - k, " %llx:%.0f", (unsigned long long)seen[i].thing, seen[i].need);
        LOG("[yoshi aim] frame %llu: %d in reach (%s), pointed at: %llx\n", (unsigned long long)frame, n_seen, list, (unsigned long long)chosen);
    }
}

static void note(uint64_t thing, uint64_t frame, float need) {
    int i = 0;
    while (i < n_seen && seen[i].thing != thing) i++;
    if (need > reach()) {  // (out of reach now: forgotten)
        if (i < n_seen) seen[i] = seen[--n_seen];
        return;
    }
    if (i == n_seen) {
        if (n_seen == MAX_THINGS) return;
        n_seen++;
    }
    seen[i].thing = thing, seen[i].frame = frame, seen[i].need = need;
}

// tools/patches.py: in place of the call to isPointing, while a tryYoshi* asks. 1: answered (x0), 0: the game asks itself
uint32_t rt_yoshi_aim_point(Cpu *c) {
    if (log_on < 0) log_on = getenv("LARECOMP_LOG_YOSHI_AIM") ? atoi(getenv("LARECOMP_LOG_YOSHI_AIM")) : 0;
    const float most = reach();
    if (!asking || most <= 0) return 0;
    const uint64_t frame = renderer_present_count();
    if (frame != chosen_frame) chosen_frame = frame, choose(frame);  // (once a frame, from what was asked before)
    const uint64_t thing = c->x[0], at = c->x[1], lr = c->x[30];
    const uint32_t size = (uint32_t)c->v[0];
    const float leeway = u2f((uint32_t)c->v[1]);
    float need = INFINITY;
    bool on = pointing(c, thing, at, size, leeway);
    // Near it, not on it: the depth the pointer reaches (size: the ground or wall it's on, as far as the camera's concerned)
    // says nothing about the thing, which is beside that line. How far the tongue reaches is Yoshi's own check (1250 from him)
    const uint32_t deep = f2u(1e6f);
    if (on) need = 0;
    else if (pointing(c, thing, at, deep, leeway + most)) {
        float lo = 0, hi = most;  // (the game's answer only changes once as the leeway grows)
        for (int i = 0; i < 7; i++) {
            const float mid = (lo + hi) / 2;
            if (pointing(c, thing, at, deep, leeway + mid)) hi = mid;
            else lo = mid;
        }
        need = hi;
    }
    note(thing, frame, need);
    static int n_logged;  // (LARECOMP_LOG_YOSHI_AIM=2: each answer in reach, 3: each answer; the first 400)
    if (log_on >= 2 && (need < INFINITY || log_on >= 3) && n_logged++ < 400)
        LOG("[yoshi aim] frame %llu: %llx asks (lock-on %llx), leeway %.1f: needs %.1f more%s\n", (unsigned long long)frame, (unsigned long long)thing,
            (unsigned long long)asking, leeway, need, on ? " (on it)" : thing == chosen && need <= most ? " (pointed at)" : "");
    c->x[0] = on || (thing == chosen && need <= most);
    c->x[30] = lr;
    return 1;
}
