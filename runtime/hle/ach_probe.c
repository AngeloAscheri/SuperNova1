// (test) Finding what the RetroAchievements sets read on the Wii in the Switch game: LARECOMP_ACH_PROBE=<run frame>.
// At that frame of a run (galaxy.c galaxy_track), the objects reachable from the game system, the scene's object
// holder, the run record and Mario - up to four pointers deep, their first 0x1000 bytes - are copied; 60 and 120
// game frames later they're compared, and every u32 that rose by exactly the frames between both times (a timer),
// is logged with its path. LARECOMP_ACH_PROBE_FIND=<u32>,...: also each place holding one of those values then.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../hle.h"

#define SPAN 0x1000
#define MAXOBJ 30000
typedef struct {
    uint64_t addr;
    int parent;
    uint32_t off;  // in the parent
} Obj;
static Obj *objs;
static int nobj;
static uint8_t *snap[3];

static bool guest(uint64_t a) { return a >= GUEST_LO && a < GUEST_HI - SPAN && !(a & 7); }
static bool readable(uint64_t a) {  // (a committed page: the kernel's regions)
    static uint64_t ra[64], rs[64];
    static int n = -1;
    if (n < 0) {
        int kernel_data_regions(uint64_t *addr, uint64_t *size, int max);
        n = kernel_data_regions(ra, rs, 64);
    }
    for (int i = 0; i < n; i++)
        if (a >= ra[i] && a + SPAN <= ra[i] + rs[i]) return true;
    return false;
}
static int find(uint64_t a) {
    for (int i = 0; i < nobj; i++) if (objs[i].addr == a) return i;
    return -1;
}
static void path(int i, char *out, size_t n) {
    char tmp[256] = "";
    while (i >= 0 && objs[i].parent >= 0) {
        char step[32];
        snprintf(step, sizeof step, "/%x", objs[i].off);
        memmove(tmp + strlen(step), tmp, strlen(tmp) + 1);
        memcpy(tmp, step, strlen(step));
        i = objs[i].parent;
    }
    snprintf(out, n, "root%d%s", i, tmp);
}
static void walk(const uint64_t *roots, int nroots) {
    if (!objs) objs = malloc(sizeof *objs * MAXOBJ);
    nobj = 0;
    for (int r = 0; r < nroots; r++)
        if (guest(roots[r]) && readable(roots[r])) objs[nobj++] = (Obj){roots[r], -1, (uint32_t)r};
    // (roots: parent -1, off = which root)
    int depth_end = nobj, depth = 0;
    for (int i = 0; i < nobj && nobj < MAXOBJ; i++) {
        if (i == depth_end) depth++, depth_end = nobj;
        if (depth >= 4) break;
        for (uint32_t o = 0; o < 0x400 && nobj < MAXOBJ; o += 8) {
            uint64_t p = *(const uint64_t *)(uintptr_t)(objs[i].addr + o);
            p &= ~7ull;
            if (!guest(p) || !readable(p) || find(p) >= 0) continue;
            objs[nobj++] = (Obj){p, i, o};
        }
    }
}
static void take(int k) {
    if (!snap[k]) snap[k] = malloc((size_t)MAXOBJ * SPAN);
    for (int i = 0; i < nobj; i++) memcpy(snap[k] + (size_t)i * SPAN, (const void *)(uintptr_t)objs[i].addr, SPAN);
}

void ach_probe(uint32_t frame, const uint64_t *roots, int nroots) {
    static long at = -2;
    if (at == -2) {
        const char *e = getenv("LARECOMP_ACH_PROBE");
        at = e ? atol(e) : -1;
    }
    if (at < 0) return;
    if (frame == (uint32_t)at) {
        walk(roots, nroots);
        take(0);
        LOG("[ach-probe] %d objects from %d roots at run frame %u\n", nobj, nroots, frame);
        const char *f = getenv("LARECOMP_ACH_PROBE_FIND");
        for (const char *s = f; s && *s;) {
            uint32_t v = (uint32_t)strtoul(s, NULL, 0);
            int shown = 0;
            for (int i = 0; i < nobj && shown < 40; i++)
                for (uint32_t o = 0; o < SPAN && shown < 40; o += 4)
                    if (*(const uint32_t *)(snap[0] + (size_t)i * SPAN + o) == v) {
                        char p[256];
                        path(i, p, sizeof p);
                        LOG("[ach-probe] %u at %s +%#x (%#llx)\n", v, p, o, (unsigned long long)(objs[i].addr + o));
                        shown++;
                    }
            s = strchr(s, ',');
            if (s) s++;
        }
    } else if (frame == (uint32_t)at + 60) {
        take(1);
    } else if (frame == (uint32_t)at + 120) {
        take(2);
        int shown = 0;
        for (int i = 0; i < nobj && shown < 200; i++)
            for (uint32_t o = 0; o < SPAN; o += 4) {
                const uint32_t a = *(const uint32_t *)(snap[0] + (size_t)i * SPAN + o), b = *(const uint32_t *)(snap[1] + (size_t)i * SPAN + o),
                               c = *(const uint32_t *)(snap[2] + (size_t)i * SPAN + o);
                if (b - a >= 50 && b - a <= 60 && c - b >= 50 && c - b <= 60) {
                    char p[256];
                    path(i, p, sizeof p);
                    LOG("[ach-probe] a timer: %s +%#x (%#llx) = %u\n", p, o, (unsigned long long)(objs[i].addr + o), c);
                    if (o >= 0x40) {  // (what's before it: a record's other fields)
                        char line[600];
                        int k = 0;
                        for (uint32_t x = o - 0x40; x < o + 0x20 && k < 560; x += 4)
                            k += snprintf(line + k, sizeof line - (size_t)k, "%s%x", x == o ? " [" : " ", *(const uint32_t *)(snap[2] + (size_t)i * SPAN + x));
                        LOG("[ach-probe]   %s ]\n", line);
                    }
                    shown++;
                }
            }
        LOG("[ach-probe] done: %d timers\n", shown);
    }
}
