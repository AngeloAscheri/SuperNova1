// The achievements Nova runs as the RetroAchievements sets write them (kind K_RA in ach_list.c): the set's own
// conditions, kept from the server (runtime/retroach.c ra_definition), evaluated each game frame by rcheevos'
// runtime over the Wii game's memory as runtime/hle/ach_wii.c answers it from the Switch game. Only achievements
// whose every field is mapped are listed as K_RA (ach_list.c); without a login the conditions aren't known, and those
// achievements wait. The game's own frames: rcheevos counts hits and deltas per frame, as on the Wii (60 a second).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../hle.h"
#include "../achievements.h"
#include "../retroach.h"
#include "../../third_party/rcheevos/include/rc_runtime.h"
#include "../../third_party/rcheevos/include/rc_error.h"
#include "../../third_party/rcheevos/src/runtime/rc_trigger.h"  // (the trigger's state, for LARECOMP_RA_TRACE)
#include "ach_list.h"
#include "ach_wii.h"

static rc_runtime_t rt;
static int rt_game = -1;
static bool rt_ok;
static uint32_t next_try;  // (frames: when to look for the conditions again)
static uint32_t frames;

static void handler(const rc_runtime_event_t *e) {
    if (e->type != RC_RUNTIME_EVENT_ACHIEVEMENT_TRIGGERED) return;
    const int g = ach_game_now();
    for (int i = 0; i < ach_count(g); i++)
        if (ach_info(g, i)->ra == e->id) {
            LOG("[achievement] the set's conditions are met: %u\n", e->id);
            ach_award(g, i, "the set's conditions");
        }
    rc_runtime_deactivate_achievement(&rt, e->id);
}

// What's active: each K_RA achievement of this game not earned yet, whose conditions are known
static int activate(int g) {
    int n = 0, wanted = 0;
    for (int i = 0; i < ach_count(g); i++) {
        if (!ach_list_is_ra(g, i) || ach_earned(g, i)) continue;
        const uint32_t id = ach_info(g, i)->ra;
        wanted++;
        if (rc_runtime_get_achievement(&rt, id)) { n++; continue; }
        char *def = ra_definition(id);
        if (!def) continue;
        const int r = rc_runtime_activate_achievement(&rt, id, def, NULL, 0);
        if (r == RC_OK) n++;
        else LOG("[achievement] %u: the set's conditions couldn't be read (%s)\n", id, rc_error_str(r));
        free(def);
    }
    static int logged = -1;
    if (n != logged) LOG("[achievement] %d of %d run as the set writes them%s\n", n, wanted, n < wanted ? " (the rest wait for the set: a RetroAchievements login)" : "");
    logged = n;
    return wanted - n;
}

void ach_ra_reset(void) {
    if (rt_ok) rc_runtime_reset(&rt);
}

void ach_ra_frame(void) {
    const int g = ach_game_now();
    frames++;
    if (g != rt_game) {
        if (rt_ok) rc_runtime_destroy(&rt);
        rc_runtime_init(&rt);
        rt_ok = true, rt_game = g, next_try = 0;
    }
    if (frames >= next_try) next_try = frames + (activate(g) ? 600 : 3600);  // (the conditions arrive with the set)
    ach_wii_frame();
    rc_runtime_do_frame(&rt, handler, ach_wii_read, NULL, NULL);
    static int trace = -1;  // (test) LARECOMP_RA_TRACE=1: each active one's state as it changes
    if (trace < 0) trace = getenv("LARECOMP_RA_TRACE") != NULL;
    if (trace && frames % 600 == 0 && g == 0) {  // (and what the Wii view answers: the stage, Mario's place)
        uint8_t b[32];
        uint32_t p = 0x6a1228;
        const uint32_t to_ctl[] = {0x24}, to_mario[] = {0x24, 0xac, 0x8, 0x8, 0x314, 0x4, 0x230};
        ach_wii_read(p, b, 4, NULL);
        uint32_t sys = (uint32_t)b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3], q = sys;
        for (size_t i = 0; i < 1; i++) { ach_wii_read((q & 0x1fffffff) + to_ctl[i], b, 4, NULL); q = (uint32_t)b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3]; }
        char stage[33] = {0};
        ach_wii_read((q & 0x1fffffff) + 0x20, (uint8_t *)stage, 32, NULL);
        q = sys;
        for (size_t i = 0; i < sizeof to_mario / sizeof *to_mario; i++) { ach_wii_read((q & 0x1fffffff) + to_mario[i], b, 4, NULL); q = (uint32_t)b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3]; }
        float xyz[3];
        for (int i = 0; i < 3; i++) {
            ach_wii_read((q & 0x1fffffff) + 0x130 + 4 * (uint32_t)i, b, 4, NULL);
            uint32_t v = (uint32_t)b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3];
            memcpy(&xyz[i], &v, 4);
        }
        LOG("[achievement] the Wii view: stage \"%s\", Mario %s at %.0f %.0f %.0f\n", stage, q ? "(there)" : "(none)", xyz[0], xyz[1], xyz[2]);
    }
    if (trace && frames % 600 == 0 && g == 1) {  // (Galaxy 2: what the Wii view answers through the set's own chains)
        uint8_t b[16];
#define BE32(a) (ach_wii_read((a), b, 4, NULL), (uint32_t)b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3])
        const uint32_t user = BE32(0xa76730) & 0x1fffffff, rec = BE32(user + 0x64) & 0x1fffffff, sky = BE32(rec + 15 * 4) & 0x1fffffff;
        uint32_t p = BE32(0x7d0e1c);
        const uint32_t chain[] = {0x1c0, 0x1c, 0x14, 0x4c, 0x20};
        for (size_t i = 0; i < 5 && p; i++) p = BE32((p & 0x1fffffff) + chain[i]);
        const uint32_t m = p & 0x1fffffff;
        float xyz[3];
        for (int i = 0; i < 3; i++) { const uint32_t v = BE32(m - 0x48 + 4 * (uint32_t)i); memcpy(&xyz[i], &v, 4); }
        ach_wii_read(m + 0xec, b, 2, NULL);
        const unsigned mode = (unsigned)b[0] << 8 | b[1];
        ach_wii_read(sky + 0x38, b, 1, NULL);
        const unsigned sky1 = b[0];
        ach_wii_read(0xa770a7, b, 1, NULL);
        LOG("[achievement] the Wii view: world %u galaxy %u star %d, coins %u purple %u time %u misses %u, lives %u, Mario %s at %.0f %.0f %.0f "
            "health %u mode %u, Sky Station star 1 %u\n",
            b[0], BE32(0xa755f8), (int)BE32(0xa75cf4), BE32(0xa75d00), BE32(0xa75d08), BE32(0xa75d10), BE32(0xa75d1c), BE32(user + 0x1d70) >> 16,
            m ? "(there)" : "(none)", xyz[0], xyz[1], xyz[2], BE32(m + 0xa4), mode, sky1);
#undef BE32
    }
    if (trace) {
        static struct { uint32_t id; int state; } was[64];
        for (int i = 0, k = 0; i < ach_count(g) && k < 64; i++) {
            if (!ach_list_is_ra(g, i)) continue;
            const rc_trigger_t *t = rc_runtime_get_achievement(&rt, ach_info(g, i)->ra);
            const int st = t ? t->state : -1;
            if (was[k].id != ach_info(g, i)->ra || was[k].state != st)
                LOG("[achievement] %u (%s): state %d at frame %u\n", ach_info(g, i)->ra, ach_info(g, i)->title, st, frames);
            was[k].id = ach_info(g, i)->ra, was[k].state = st, k++;
        }
    }
}
