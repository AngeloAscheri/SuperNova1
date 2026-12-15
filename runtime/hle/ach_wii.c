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
//   (its SceneControlInfo: scene and stage names, scenario; +0xAC Scene -> +0x10 its objects, +0x08 its object lists
//   -> +0x08 the movement list -> +0x00 its categories (each actor's list) and +0x314 -> +0x04 MarioActor (a neighbor
//   in the heap the set's authors found), -> +0x230 Mario).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../hle.h"
#include "ach_wii.h"
#include "galaxy.h"
#include "../achievements.h"

static bool in_guest(uint64_t a) { return a >= GUEST_LO && a < GUEST_HI - 0x1000; }
static uint64_t rd64(uint64_t a) { return in_guest(a) ? *(const uint64_t *)(uintptr_t)a : 0; }  // (any alignment: x86-64)
static uint64_t ptr(uint64_t a) { const uint64_t p = rd64(a); return in_guest(p) ? p : 0; }

// ------------------------------------------------------------------ kinds and their fields
enum { T_PTR, T_U8, T_U16, T_U32, T_BYTES, T_FN, T_BYTES32 };  // (T_BYTES32: 32-bit values, each turned big-endian)
typedef struct Kind Kind;
typedef struct {
    uint32_t off;   // Wii
    uint8_t size;   // bytes on the Wii (T_BYTES: how many)
    uint8_t type;
    uint32_t sw;    // the Switch object's offset (T_PTR: where the pointer is)
    const Kind *to; // T_PTR: what it points to
    uint64_t (*fn)(uint64_t obj);  // T_FN: the value; T_PTR (if set): the object pointed to; from the Switch object
} Field;
struct Kind {
    const char *name;
    uint32_t span;              // how far the Wii fields go (its window's size)
    const Field *fields;
    int nfields;
    uint32_t wstride, sstride;  // an array: its fields repeat every wstride bytes on the Wii, sstride on the Switch
};
#define KIND(n, span, f) {n, span, f, (int)(sizeof f / sizeof *f), 0, 0}
#define ARRAY(n, span, f, ws, ss) {n, span, f, (int)(sizeof f / sizeof *f), ws, ss}
#define PTR(o, s, k) {o, 4, T_PTR, s, &k, NULL}
#define PTRF(o, fn, k) {o, 4, T_PTR, 0, &k, fn}
#define U8(o, s) {o, 1, T_U8, s, NULL, NULL}
#define U16(o, s) {o, 2, T_U16, s, NULL, NULL}
#define U32(o, s) {o, 4, T_U32, s, NULL, NULL}
#define BYTES(o, n, s) {o, n, T_BYTES, s, NULL, NULL}
#define WORDS(o, n, s) {o, n, T_BYTES32, s, NULL, NULL}
#define FN(o, n, f) {o, n, T_FN, 0, NULL, f}

// Bitfields: the Wii's compiler gave the first one the word's top bit, the Switch's its lowest - the same word reversed
static uint32_t rev32(uint32_t v) {
    v = (v >> 1 & 0x55555555u) | (v & 0x55555555u) << 1;
    v = (v >> 2 & 0x33333333u) | (v & 0x33333333u) << 2;
    v = (v >> 4 & 0x0F0F0F0Fu) | (v & 0x0F0F0F0Fu) << 4;
    v = (v >> 8 & 0x00FF00FFu) | (v & 0x00FF00FFu) << 8;
    return v >> 16 | v << 16;
}
static uint64_t bits10(uint64_t o) { return rev32(*(const uint32_t *)(uintptr_t)(o + 0x10)); }
static uint64_t bits14(uint64_t o) { return rev32(*(const uint32_t *)(uintptr_t)(o + 0x14)); }
static uint64_t bits18(uint64_t o) { return rev32(*(const uint32_t *)(uintptr_t)(o + 0x18)); }
static uint64_t bits1c(uint64_t o) { return rev32(*(const uint32_t *)(uintptr_t)(o + 0x1c)); }

// An actor's name: the Wii's NameObj points its name at a string that's always at the same place, in the program or in
// the object name table (StageData/ObjNameTable.arc, loaded at 0x91ED9140), and the sets compare that pointer. The
// Switch's names are the same words in UTF-8: these are the ones the sets look for, at their Wii addresses
static const struct { uint32_t wii; const char *name; } k_names1[] = {
    {0x8056aae4u, "カメックビーム用ジェット亀"}, {0x8056e118u, "陸ノコ用ジェット亀"}, {0x80588e00u, "ワンワン"},
    {0x805cd26bu, "１ＵＰキノコ(create)"}, {0x91edd56du, "新１ＵＰキノコ"}, {0x91eddc58u, "ボスベーゴマン"},
    {0x91eddc8bu, "ボスカメック"}, {0x91eddca4u, "ボスカメック2"}, {0x91edeb83u, "チコ集め"},
    {0x91edeceeu, "動くクリスタルケージ"}, {0x91edf628u, "砂漠UPスイッチ"}, {0x91edf7bfu, "ドドリュウ"},
    {0x91edf998u, "エレクトリックバズーカ"}, {0x91edfa60u, "クリボー全滅チェッカー"}, {0x91ee00e9u, "フリップパネル監視者"},
    {0x91ee01eeu, "フロターオタキングフローター"}, {0x91ee3624u, "クッパ大王（ＶＳ１）"}, {0x91ee3642u, "クッパ大王（ＶＳ２）"},
    {0x91ee3660u, "クッパ大王（ＶＳ３）"}, {0x91ee6a8cu, "オタキング"}, {0x91ee6cf0u, "ペタリ"}, {0x91ee7e28u, "逃げウサギ集め"},
    {0x91ee8dccu, "付着点[クモの巣]"}, {0x91eeba95u, "ウォーターバズーカ"}, {0x91eebafbu, "ウォーターバズーカ塔リフトＢ"},
};
static uint64_t name1(uint64_t obj) {  // (NameObj's mName: the Switch's +8)
    const uint64_t p = rd64(obj + 8);
    if (!in_guest(p)) return 0;
    const char *s = (const char *)(uintptr_t)p;
    for (size_t i = 0; i < sizeof k_names1 / sizeof *k_names1; i++)
        if (!strcmp(s, k_names1[i].name)) return k_names1[i].wii;
    uint32_t h = 2166136261u;  // (another name: an address of its own, never one of those)
    for (; *s; s++) h = (h ^ (uint8_t)*s) * 16777619u;
    return 0x8E000000u | (h & 0xFFFFFu);
}

// ------------------------------------------------------------------ Galaxy
#define SYS1 (MAIN_BASE + 0xaa455178ull)  // (game.c's k_system)
static uint64_t g1_sys(uint64_t p) { (void)p; return ptr(SYS1); }
static uint64_t f_mario(uint64_t p) { (void)p; return gx_mario(); }

extern const Kind k1_sys, k1_gsd, k1_temp, k1_seq, k1_user, k1_holder, k1_play, k1_ctl, k1_scene, k1_objs, k1_result, k1_lists,
    k1_moves, k1_cats, k1_elems, k1_actor, k1_mref, k1_mactor, k1_mario;
static const Field f1_abs[] = {PTRF(0x6a1228, g1_sys, k1_sys)};
static const Field f1_sys[] = {PTR(0x0C, 0x18, k1_gsd), PTR(0x24, 0x48, k1_ctl)};
static const Field f1_gsd[] = {PTR(0x00, 0x00, k1_temp), PTR(0x08, 0x10, k1_seq)};
// GameDataTemporaryInGalaxy: mStageClearStatus, mPowerStarId, mStarPieceNum, mLast1upStarPieceNum, mCoinNum
static const Field f1_temp[] = {U32(0x08, 0x0C), U16(0x0C, 0x10), U32(0x40, 0x44), U32(0x44, 0x48), U32(0x48, 0x4C)};
static const Field f1_seq[] = {PTR(0x0C, 0x18, k1_user)};
static const Field f1_user[] = {PTR(0x00, 0x00, k1_holder), U8(0x08, 0x10)};  // (mIsPlayerMario)
static const Field f1_holder[] = {PTR(0x08, 0x10, k1_play)};
// GameDataPlayerStatus: mPlayerLeft, mStockedStarPiece, mStoryProgress, mPlayerLeftSupply (seen in a file: 4 lives,
// 1220 Star Bits, 60)
static const Field f1_play[] = {U16(0x04, 0x08), U32(0x08, 0x0C), U8(0x0C, 0x10), U16(0x0E, 0x12)};
// SceneControlInfo (current): mScene[32], mStage[32], mScenarioNo; then the scene
static const Field f1_ctl[] = {BYTES(0x00, 32, 0x00), BYTES(0x20, 32, 0x20), U32(0x40, 0x40), PTR(0xAC, 0xc8, k1_scene)};
static const Field f1_scene[] = {PTR(0x08, 0x10, k1_lists), PTR(0x10, 0x20, k1_objs)};
// SceneObjHolder: its objects by number; 0x24 the ScenePlayingResult (mCoinNum, mPurpleCoinNum)
static const Field f1_objs[] = {PTR(0x24 * 4, 0x24 * 8, k1_result)};
static const Field f1_result[] = {U32(0x0C, 0x14), U32(0x10, 0x18)};
// The object lists: the movement list (NameObjCategoryList: its categories' array; on the Switch 0x28 bytes each, the
// count at +0x10, seen), and MarioActor through the heap neighbor the set walks
static const Field f1_lists[] = {PTR(0x08, 0x10, k1_moves)};
static const Field f1_moves[] = {PTR(0x00, 0x00, k1_cats), PTRF(0x314, f_mario, k1_mref)};
static const Field f1_cats[] = {PTR(0x00, 0x00, k1_elems), U32(0x08, 0x10)};
static const Field f1_elems[] = {PTR(0x00, 0x00, k1_actor)};
// A LiveActor: its name, mPosition ... mGravity, its flags (mIsDead ...; the Switch's +0x90, seen)
static const Field f1_actor[] = {FN(0x04, 4, name1), WORDS(0x0C, 0x3C, 0x14), BYTES(0x68, 9, 0x90)};
static const Field f1_mref[] = {PTRF(0x04, f_mario, k1_mactor)};
// MarioActor: LiveActor's (as above; Mario's last flag is set, seen), mMario (+0x3c0: the module pointing back at it),
// _37C (frames since he took control: +0x524, seen counting), mHealth, mPlayerMode
static const Field f1_mactor[] = {FN(0x04, 4, name1), WORDS(0x0C, 0x3C, 0x14), BYTES(0x68, 9, 0x90), PTR(0x230, 0x3c0, k1_mario),
                                  U32(0x37C, 0x524), U32(0x380, 0x528), U16(0x3D4, 0x57c)};
// Mario (the module; Switch: 0x10 bytes of MarioModule, then as the Wii's): mMovementStates and _10 (bitfields, seen:
// "jumping" is the Switch word's lowest bit while he's in the air), mPosition (+0x140, seen to be the actor's),
// mVelocity
static const Field f1_mario[] = {FN(0x08, 4, bits10), FN(0x0C, 4, bits14), FN(0x10, 4, bits18), FN(0x14, 4, bits1c), WORDS(0x130, 12, 0x140),
                                 WORDS(0x160, 12, 0x170)};
static const Kind k1_abs = KIND("Galaxy", 0, f1_abs);
const Kind k1_sys = KIND("GameSystem", 0x40, f1_sys);
const Kind k1_gsd = KIND("GameSequenceDirector", 0x10, f1_gsd);
const Kind k1_temp = KIND("GameDataTemporaryInGalaxy", 0x60, f1_temp);
const Kind k1_seq = KIND("SaveDataHandleSequence", 0x20, f1_seq);
const Kind k1_user = KIND("UserFile", 0x10, f1_user);
const Kind k1_holder = KIND("GameDataHolder", 0x40, f1_holder);
const Kind k1_play = KIND("GameDataPlayerStatus", 0x20, f1_play);
const Kind k1_ctl = KIND("GameSystemSceneController", 0xC0, f1_ctl);
const Kind k1_scene = KIND("Scene", 0x20, f1_scene);
const Kind k1_objs = KIND("SceneObjHolder", 0x200, f1_objs);
const Kind k1_result = KIND("ScenePlayingResult", 0x20, f1_result);
const Kind k1_lists = KIND("SceneNameObjListExecutor", 0x20, f1_lists);
const Kind k1_moves = KIND("NameObjCategoryList", 0x400, f1_moves);
const Kind k1_cats = ARRAY("its categories", 0x400, f1_cats, 0x14, 0x28);
const Kind k1_elems = ARRAY("a category's NameObjs", 0x400, f1_elems, 4, 8);
const Kind k1_actor = KIND("LiveActor", 0x400, f1_actor);
const Kind k1_mref = KIND("(MarioActor's neighbor)", 0x10, f1_mref);
const Kind k1_mactor = KIND("MarioActor", 0x1000, f1_mactor);
const Kind k1_mario = KIND("Mario", 0x1000, f1_mario);

// ------------------------------------------------------------------ the made-up addresses
// The fixed addresses (each game's root kind) live below FAKE; each object reached through a pointer gets a window
// from FAKE up, the same one for the same path while the game runs (rcheevos keeps a read's last values by address).
#define FAKE 0x00B00000u
#define FAKE_END 0x01000000u
#define NEG 0x100u  // (a window starts this far below its object: some sets read just before a pointer)
typedef struct {
    const Kind *kind;
    int parent;       // the node it was reached from (-1: the root)
    uint32_t off;     // the field there (its Wii offset in the parent)
    const Field *via; // that field
    uint32_t sw_add;  // and where in the parent's Switch object (an array's element)
    uint32_t base;    // its address (the window: base - NEG .. base + span)
    uint64_t sw;      // the Switch object this frame (0: none)
    uint32_t seen;    // the frame sw is from
} Node;
static Node nodes[1024];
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
        if (d->via->fn) d->sw = d->parent < 0 || parent ? d->via->fn(parent) : 0;
        else d->sw = parent ? ptr(parent + d->via->sw + d->sw_add) : 0;
        d->seen = frame_no;
    }
    return d->sw;
}
static int child(int parent, uint32_t off, const Field *via, uint32_t sw_add) {
    for (int i = 0; i < nnodes; i++)
        if (nodes[i].parent == parent && nodes[i].off == off && nodes[i].via == via) return i;
    const Kind *k = via->to;
    const uint32_t size = (k->span + NEG + 0xFF) & ~0xFFu;
    if (nnodes == (int)(sizeof nodes / sizeof *nodes) || next_free + size > FAKE_END) return -1;
    nodes[nnodes] = (Node){k, parent, off, via, sw_add, next_free, 0, 0};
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
    uint32_t sub = off, add = 0;  // (an array: the field within the element, the element's place on the Switch)
    if (k->wstride) sub = off % k->wstride, add = off / k->wstride * k->sstride;
    for (int i = 0; i < k->nfields; i++) {
        const Field *f = &k->fields[i];
        if (sub < f->off || sub >= f->off + f->size) continue;
        const uint64_t obj = n < 0 ? 0 : node_sw(n);
        uint8_t v[64] = {0};
        if (f->type == T_PTR) {
            const int c = child(n, off - (sub - f->off), f, add);
            if (c >= 0 && node_sw(c)) put_be(v, 0x80000000u | nodes[c].base, 4);
        } else if (obj && f->type == T_BYTES) {
            memcpy(v, (const void *)(uintptr_t)(obj + add + f->sw), f->size);
        } else if (obj && f->type == T_BYTES32) {
            for (uint32_t j = 0; j + 4 <= f->size; j += 4) put_be(v + j, *(const uint32_t *)(uintptr_t)(obj + add + f->sw + j), 4);
        } else if (obj) {
            uint32_t x = 0;
            switch (f->type) {
            case T_U8: x = *(const uint8_t *)(uintptr_t)(obj + add + f->sw); break;
            case T_U16: x = *(const uint16_t *)(uintptr_t)(obj + add + f->sw); break;
            case T_U32: x = *(const uint32_t *)(uintptr_t)(obj + add + f->sw); break;
            case T_FN: x = (uint32_t)f->fn(obj + add); break;
            }
            put_be(v, x, f->size);
        }
        return v[sub - f->off];
    }
    miss(k, sub);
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
