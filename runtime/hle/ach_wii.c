// The Wii game's memory as the RetroAchievements sets' conditions read it (runtime/hle/ach_ra.c), answered from the
// Switch game. The sets were written for the Wii games: they walk pointer chains from a few fixed addresses down to
// the fields they test. The Switch games are the same games built anew for 64 bits, so the same objects exist with
// other layouts. Here each object such a chain reaches is a "kind" with its Wii fields, each answered from the Switch
// object's own (the offsets found in the decompilations' layouts and checked in the running game) or from what
// runtime/hle/galaxy.c knows. A pointer field answers a made-up address: a window for the object it points to, so
// the next step of the chain lands in it. Nothing is written; anything not mapped reads 0 and is logged once.
//
// Galaxy (RMGE01, Petari's names):
//   0x806A1228 GameSystem* -> +0x0C GameSequenceDirector (-> +0x00 GameDataTemporaryInGalaxy, +0x08 the save data
//   sequence -> +0x0C UserFile -> +0x00 GameDataHolder -> +0x08 GameDataPlayerStatus) and +0x24 the scene controller
//   (its SceneControlInfo: scene and stage names, scenario; +0xAC Scene -> +0x08 its object lists -> +0x08 the
//   movement list -> +0x314 -> +0x04 MarioActor (a neighbor in the heap the set's authors found), -> +0x230 Mario).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../hle.h"
#include "ach_wii.h"
#include "galaxy.h"
#include "../achievements.h"

static bool guest(uint64_t a) { return a >= GUEST_LO && a < GUEST_HI - 0x1000 && !(a & 7); }
static uint64_t at(uint64_t a) { return guest(a) ? *(const uint64_t *)(uintptr_t)a : 0; }

// ------------------------------------------------------------------ kinds and their fields
enum { T_PTR, T_U8, T_U16, T_U32, T_F32, T_BYTES, T_FN };
typedef struct Kind Kind;
typedef struct {
    uint32_t off;   // Wii
    uint8_t size;   // bytes on the Wii (T_BYTES: how many)
    uint8_t type;
    uint32_t sw;    // the Switch object's offset (T_PTR: unused)
    const Kind *to; // T_PTR: what it points to
    uint32_t (*fn)(uint64_t obj);  // T_FN: the value, from the Switch object
} Field;
struct Kind {
    const char *name;
    uint64_t (*find)(uint64_t parent);  // the Switch object, from its parent's (0: none)
    uint32_t span;                       // how far the Wii fields go (its window's size)
    const Field *fields;
    int nfields;
};
#define KIND(n, find, span, f) {n, find, span, f, (int)(sizeof f / sizeof *f)}

// ------------------------------------------------------------------ Galaxy
#define SYS1 (MAIN_BASE + 0xaa455178ull)  // (game.c's k_system)
static uint64_t g1_sys(uint64_t p) { (void)p; return at(SYS1); }
static uint64_t f_at18(uint64_t p) { return at(p + 0x18); }
static uint64_t f_at10(uint64_t p) { return at(p + 0x10); }
static uint64_t f_at00(uint64_t p) { return at(p); }
static uint64_t f_at48(uint64_t p) { return at(p + 0x48); }
static uint64_t f_atc8(uint64_t p) { return at(p + 0xc8); }
static uint64_t f_self(uint64_t p) { return p; }
static uint64_t f_mario(uint64_t p) { (void)p; return gx_mario(); }
static uint32_t pos_x(uint64_t m) { uint32_t v; memcpy(&v, (const void *)(uintptr_t)(m + 0x14), 4); return v; }
static uint32_t pos_y(uint64_t m) { uint32_t v; memcpy(&v, (const void *)(uintptr_t)(m + 0x18), 4); return v; }
static uint32_t pos_z(uint64_t m) { uint32_t v; memcpy(&v, (const void *)(uintptr_t)(m + 0x1c), 4); return v; }

extern const Kind k1_sys, k1_gsd, k1_temp, k1_seq, k1_user, k1_holder, k1_play, k1_ctl, k1_scene, k1_lists, k1_moves, k1_mref,
    k1_mactor, k1_mario;
static const Field f1_abs[] = {{0x6a1228, 4, T_PTR, 0, &k1_sys, NULL}};
static const Field f1_sys[] = {{0x0C, 4, T_PTR, 0, &k1_gsd, NULL}, {0x24, 4, T_PTR, 0, &k1_ctl, NULL}};
static const Field f1_gsd[] = {{0x00, 4, T_PTR, 0, &k1_temp, NULL}, {0x08, 4, T_PTR, 0, &k1_seq, NULL}};
// GameDataTemporaryInGalaxy: mStageClearStatus, mPowerStarId, mStarPieceNum, mLast1upStarPieceNum, mCoinNum
static const Field f1_temp[] = {{0x08, 4, T_U32, 0x0C, NULL, NULL}, {0x0C, 2, T_U16, 0x10, NULL, NULL}, {0x40, 4, T_U32, 0x44, NULL, NULL},
                                {0x44, 4, T_U32, 0x48, NULL, NULL}, {0x48, 4, T_U32, 0x4C, NULL, NULL}};
static const Field f1_seq[] = {{0x0C, 4, T_PTR, 0, &k1_user, NULL}};
static const Field f1_user[] = {{0x00, 4, T_PTR, 0, &k1_holder, NULL}, {0x08, 1, T_U8, 0x10, NULL, NULL}};  // (mIsPlayerMario)
static const Field f1_holder[] = {{0x08, 4, T_PTR, 0, &k1_play, NULL}};
// GameDataPlayerStatus: mPlayerLeft, mStockedStarPiece, mStoryProgress, mPlayerLeftSupply
static const Field f1_play[] = {{0x04, 2, T_U16, 0x08, NULL, NULL}, {0x08, 4, T_U32, 0x0C, NULL, NULL}, {0x0C, 1, T_U8, 0x10, NULL, NULL},
                                {0x0E, 2, T_U16, 0x12, NULL, NULL}};
// SceneControlInfo (current): mScene[32], mStage[32], mScenarioNo; then the scene
static const Field f1_ctl[] = {{0x00, 32, T_BYTES, 0x00, NULL, NULL}, {0x20, 32, T_BYTES, 0x20, NULL, NULL}, {0x40, 4, T_U32, 0x40, NULL, NULL},
                               {0xAC, 4, T_PTR, 0, &k1_scene, NULL}};
static const Field f1_scene[] = {{0x08, 4, T_PTR, 0, &k1_lists, NULL}};
static const Field f1_lists[] = {{0x08, 4, T_PTR, 0, &k1_moves, NULL}};
static const Field f1_moves[] = {{0x314, 4, T_PTR, 0, &k1_mref, NULL}};
static const Field f1_mref[] = {{0x04, 4, T_PTR, 0, &k1_mactor, NULL}};
// MarioActor: mMario, mHealth, mPlayerMode
static const Field f1_mactor[] = {{0x230, 4, T_PTR, 0, &k1_mario, NULL}, {0x380, 4, T_U32, 0x528, NULL, NULL}, {0x3D4, 2, T_U16, 0x57c, NULL, NULL}};
// Mario: mPosition - answered with MarioActor's (LiveActor's translation, +0x14 on Switch), which follows it
static const Field f1_mario[] = {{0x130, 4, T_FN, 0, NULL, pos_x}, {0x134, 4, T_FN, 0, NULL, pos_y}, {0x138, 4, T_FN, 0, NULL, pos_z}};
static const Kind k1_abs = KIND("Galaxy", g1_sys, 0, f1_abs);
const Kind k1_sys = KIND("GameSystem", g1_sys, 0x40, f1_sys);
const Kind k1_gsd = KIND("GameSequenceDirector", f_at18, 0x10, f1_gsd);
const Kind k1_temp = KIND("GameDataTemporaryInGalaxy", f_at00, 0x60, f1_temp);
const Kind k1_seq = KIND("SaveDataHandleSequence", f_at10, 0x20, f1_seq);
const Kind k1_user = KIND("UserFile", f_at18, 0x10, f1_user);
const Kind k1_holder = KIND("GameDataHolder", f_at00, 0x40, f1_holder);
const Kind k1_play = KIND("GameDataPlayerStatus", f_at10, 0x20, f1_play);
const Kind k1_ctl = KIND("GameSystemSceneController", f_at48, 0xC0, f1_ctl);
const Kind k1_scene = KIND("Scene", f_atc8, 0x20, f1_scene);
const Kind k1_lists = KIND("SceneNameObjListExecutor", f_at10, 0x20, f1_lists);
const Kind k1_moves = KIND("NameObjCategoryList", f_at10, 0x400, f1_moves);
const Kind k1_mref = KIND("(MarioActor's neighbor)", f_mario, 0x10, f1_mref);
const Kind k1_mactor = KIND("MarioActor", f_self, 0x1000, f1_mactor);
const Kind k1_mario = KIND("Mario", f_self, 0x1000, f1_mario);

// ------------------------------------------------------------------ the made-up addresses
// The fixed addresses (each game's root kind) live below FAKE; each object reached through a pointer gets a window
// from FAKE up, the same one for the same path while the game runs (rcheevos keeps a read's last values by address).
#define FAKE 0x00B00000u
#define FAKE_END 0x01000000u
#define NEG 0x100u  // (a window starts this far below its object: some sets read just before a pointer)
typedef struct {
    const Kind *kind;
    int parent;       // the node it was reached from (-1: the root)
    uint32_t off;     // the field there
    uint32_t base;    // its address (the window: base - NEG .. base + span)
    uint64_t sw;      // the Switch object this frame (0: none)
    uint32_t seen;    // the frame sw is from
} Node;
static Node nodes[512];
static int nnodes;
static uint32_t next_free = FAKE + NEG, frame_no = 1;
static int unmapped;

static const Kind *root_kind(void) { return ach_game_now() == 0 ? &k1_abs : NULL; }
void ach_wii_frame(void) { frame_no++; }
int ach_wii_unmapped(void) { return unmapped; }

static uint64_t node_sw(int n) {
    Node *d = &nodes[n];
    if (d->seen != frame_no) {
        const uint64_t parent = d->parent < 0 ? 0 : node_sw(d->parent);
        d->sw = d->parent < 0 || parent ? d->kind->find(parent) : 0;
        d->seen = frame_no;
    }
    return d->sw;
}
static int child(int parent, uint32_t off, const Kind *k) {
    for (int i = 0; i < nnodes; i++)
        if (nodes[i].parent == parent && nodes[i].off == off && nodes[i].kind == k) return i;
    const uint32_t size = (k->span + NEG + 0xFF) & ~0xFFu;
    if (nnodes == (int)(sizeof nodes / sizeof *nodes) || next_free + size > FAKE_END) return -1;
    nodes[nnodes] = (Node){k, parent, off, next_free, 0, 0};
    next_free += size;
    return nnodes++;
}
static void miss(const Kind *k, uint32_t off) {
    static struct { const Kind *k; uint32_t off; } seen[256];
    static int n;
    for (int i = 0; i < n; i++) if (seen[i].k == k && seen[i].off == off) return;
    if (n < 256) seen[n].k = k, seen[n].off = off, n++;
    unmapped++;
    LOG("[achievement] the set reads %s +%#x: not mapped (read as 0)\n", k->name, off);
}
static void put_be(uint8_t *out, uint32_t v, int size) {
    for (int i = 0; i < size; i++) out[i] = (uint8_t)(v >> (8 * (size - 1 - i)));
}
// One byte of a node's Wii memory
static uint8_t byte_at(int n, uint32_t off) {
    const Kind *k = n < 0 ? root_kind() : nodes[n].kind;
    if (!k) return 0;
    for (int i = 0; i < k->nfields; i++) {
        const Field *f = &k->fields[i];
        if (off < f->off || off >= f->off + f->size) continue;
        const uint64_t obj = n < 0 ? 0 : node_sw(n);
        uint8_t v[32] = {0};
        if (f->type == T_PTR) {
            int c = child(n, f->off, f->to);
            if (c >= 0 && node_sw(c)) put_be(v, 0x80000000u | nodes[c].base, 4);
        } else if (obj && f->type == T_BYTES) {
            memcpy(v, (const void *)(uintptr_t)(obj + f->sw), f->size);
        } else if (obj) {
            uint32_t x = 0;
            switch (f->type) {
            case T_U8: x = *(const uint8_t *)(uintptr_t)(obj + f->sw); break;
            case T_U16: x = *(const uint16_t *)(uintptr_t)(obj + f->sw); break;
            case T_U32: case T_F32: x = *(const uint32_t *)(uintptr_t)(obj + f->sw); break;
            case T_FN: x = f->fn(obj); break;
            }
            put_be(v, x, f->size);
        }
        return v[off - f->off];
    }
    miss(k, off);
    return 0;
}
uint32_t ach_wii_read(uint32_t address, uint8_t *buffer, uint32_t num_bytes, void *ud) {
    (void)ud;
    for (uint32_t i = 0; i < num_bytes; i++) {
        buffer[i] = 0;
        const uint32_t a = address + i;
        int n = -1;
        uint32_t off = a;
        if (a >= FAKE) {
            n = -2;
            for (int k = 0; k < nnodes; k++)
                if (a + NEG >= nodes[k].base && a < nodes[k].base + nodes[k].kind->span) { n = k, off = a - nodes[k].base; break; }
            if (n == -2) continue;  // (no window there: 0)
        } else if (a < 0x3100) {
            continue;  // (the Wii's low memory: where a chain through a null pointer lands, as before Mario's there)
        }
        buffer[i] = byte_at(n, off);
    }
    return num_bytes;
}
