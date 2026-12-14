// The picture's shape: as wide as the window instead of 16:9 (Video "Aspect ratio": Unlocked).
//
// Galaxy draws a squeezed picture, as Wii games do: its frame buffer is the same size whatever the shape, and its
// camera's aspect ratio and the width its 2D is laid out in (832 units in the first game, 812 in the second, 456 high)
// say how far that's to be stretched. So a wider window needs only those to say so (tools/patches.py PICTURE) and the
// finished picture drawn over all of it (runtime/vk/guest.c draw_frame): culling, the HUD's corners, the pointer and
// the screen effects follow from the game's own numbers.
#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "../hle.h"
#include "../settings.h"
#include "picture.h"

static _Atomic uint32_t shape_bits;  // the window's width over 16:9's, 1..2 (0: not known yet, 1)

// Each presented frame: the window's size. (test) LARECOMP_ASPECT=<w>:<h> a shape whatever the window
void picture_window(uint32_t w, uint32_t h) {
    float s = h ? (float)w / (float)h / (16.0f / 9) : 1;
    static float forced = -1;
    if (forced < 0) {
        float a = 0, b = 0;
        const char *e = getenv("LARECOMP_ASPECT");
        forced = e && sscanf(e, "%f:%f", &a, &b) == 2 && b > 0 ? a / b / (16.0f / 9) : 0;
    }
    if (forced > 0) s = forced;
    else if (g_settings.aspect != ASPECT_UNLOCKED) s = 1;
    if (s < 1.005f) s = 1;  // (16:9 and taller windows: 16:9, with bars above and below)
    if (s > 2) s = 2;       // (32:9)
    uint32_t b;
    memcpy(&b, &s, 4);
    if (b != shape_bits) LOG("[picture] %.2f:9 (window %ux%u)\n", s * 16, w, h);
    shape_bits = b;
}
float picture_shape(void) {
    uint32_t b = shape_bits;
    float s;
    memcpy(&s, &b, 4);
    return b ? s : 1;
}
bool widescreen_allowed(void) { return g_settings.aspect == ASPECT_UNLOCKED; }

// ---- the game's numbers (tools/patches.py)
static uint32_t f2b(float f) { uint32_t b; memcpy(&b, &f, 4); return b; }
static float b2f(uint32_t b) { float f; memcpy(&f, &b, 4); return f; }
// While on, the calling thread's 2D is the game's own 16:9 width (what it draws into a texture, not for the screen)
static _Thread_local bool own_width;
void rt_screen_own_width(uint32_t on) { own_width = on; }
uint32_t rt_screen_width(uint32_t w) { return own_width ? w : (uint32_t)lroundf((float)w * picture_shape() / 2) * 2; }
uint32_t rt_screen_width_f(uint32_t bits) { return f2b((float)rt_screen_width((uint32_t)b2f(bits))); }
// LayoutManager::calcAnim's: the manager too. Its pieces that keep their shape in a 16:9 picture and are as wide as that
// (backgrounds, the bars above and below, the bands behind text: 810 to 832 units in either game, or 1400; nothing with a
// drawing on it) are to fill a wider one as well.
// nw4r::lyt::Pane: its link in its parent's list at 8, its children's list at 0x20 (count, first, last), its place at
// 0x58, its scale at 0x70, its size at 0x78, where its origin is at 0xEA (0 1 2: left, center, right), its flags at 0xEB
// (4: it keeps its shape), its name at 0xEC
#define WIDE_PANES 256
static struct { uint64_t pane; float width, x, set_width, set_x; } wide[WIDE_PANES];  // (its own, and as last set)
static void widen_pane(uint64_t pane, float shape) {
    float *x = (float *)(uintptr_t)(pane + 0x58), *w = (float *)(uintptr_t)(pane + 0x78);
    uint32_t h = (uint32_t)(pane >> 3) * 2654435761u >> 24, i = h, at = h;
    do {
        if (wide[i].pane == pane || !wide[i].pane) { at = i; break; }
        i = (i + 1) % WIDE_PANES;
    } while (i != h);
    if (wide[at].pane != pane || *w != wide[at].set_width) wide[at].pane = pane, wide[at].width = *w, wide[at].x = *x;
    else if (*x != wide[at].set_x) wide[at].x = *x;
    float own = wide[at].width, to = fmaxf(own, fminf(own, 832) * shape);
    *w = wide[at].set_width = to;
    uint8_t origin = *(uint8_t *)(uintptr_t)(pane + 0xEA) % 3;
    *x = wide[at].set_x = origin == 1 ? wide[at].x : wide[at].x * to / own;
}
static void widen_panes(uint64_t pane, float shape, float scale, bool keeps, int depth) {
    const bool log = getenv("LARECOMP_LOG_LAYOUTS") != NULL;
    uint32_t kids = *(uint32_t *)(uintptr_t)(pane + 0x20);
    uint64_t at = *(uint64_t *)(uintptr_t)(pane + 0x28);
    scale *= *(float *)(uintptr_t)(pane + 0x70);
    keeps |= (*(uint8_t *)(uintptr_t)(pane + 0xEB) & 4) != 0;
    float w = *(float *)(uintptr_t)(pane + 0x78) * scale;
    bool known = false;
    for (uint32_t h = (uint32_t)(pane >> 3) * 2654435761u >> 24, i = h; wide[i].pane;) {
        if (wide[i].pane == pane) { known = true; break; }
        if ((i = (i + 1) % WIDE_PANES) == h) break;
    }
    if (keeps && depth && ((w >= 800 && w <= 840) || fabsf(w - 1400) < 1 || known)) {
        if (log && !known) LOG("[layout] as wide as the picture: %s (%.0f units)\n", (const char *)(uintptr_t)(pane + 0xEC), w);
        if (shape > 1 || known) widen_pane(pane, shape);
    }
    for (uint32_t i = 0; i < kids && i < 256 && at && depth < 12; i++, at = *(uint64_t *)(uintptr_t)at) widen_panes(at - 8, shape, scale, keeps, depth + 1);
}
uint32_t rt_layout_adjust(uint32_t bits);
uint32_t rt_layout_adjust_of(uint32_t bits, uint64_t manager) {
    uint64_t lay = *(uint64_t *)(uintptr_t)(manager + 8), root = lay ? *(uint64_t *)(uintptr_t)(lay + 0x20) : 0;
    static bool widened;
    float shape = picture_shape();
    if (root && (shape > 1 || widened)) widened = true, widen_panes(root, shape, 1, false, 0);
    return rt_layout_adjust(bits);
}
uint32_t rt_layout_adjust(uint32_t bits) { return f2b(b2f(bits) / picture_shape()); }
uint32_t rt_screen_aspect(uint32_t bits) { return f2b(b2f(bits) * picture_shape()); }

// A model made to cover the 16:9 picture: its 3x4 matrix's sideways axis made as much longer as the picture is wider
void rt_widen_matrix(uint64_t m) {
    float *f = (float *)(uintptr_t)m, s = picture_shape();
    f[0] *= s, f[4] *= s, f[8] *= s;
}
