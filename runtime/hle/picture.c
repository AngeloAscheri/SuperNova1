// The picture's shape: the window's instead of 16:9, or 16:10 (Video "Picture shape").
//
// Galaxy draws a squeezed picture, as Wii games do: its frame buffer is the same size whatever the shape, and its
// camera's aspect ratio and the width its 2D is laid out in (832 units in the first game, 812 in the second, 456 high)
// say how far that's to be stretched. So a wider window needs only those to say so (tools/patches.py PICTURE) and the
// finished picture drawn over all of it (runtime/vk/guest.c draw_frame): culling, the HUD's corners, the pointer and
// the screen effects follow from the game's own numbers.
//
// A window less wide than 16:9 (16:10, 3:2, 4:3) works the same way: both games still lay out for 4:3. Their 4:3 cuts the
// view's sides off; here the camera's field of view grows instead, so what 16:9 shows is all there, with more above and
// below it.
#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "../hle.h"
#include "../settings.h"
#include "picture.h"

static _Atomic uint32_t shape_bits;  // the window's width over 16:9's, 0.75..2 (0: not known yet, 1)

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
    else if (g_settings.aspect == ASPECT_16_10) s = 16.0f / 10 / (16.0f / 9);  // (0.9: the Steam Deck's, bars in another window)
    else if (g_settings.aspect != ASPECT_UNLOCKED) s = 1;
    if (fabsf(s - 1) < 0.005f) s = 1;
    if (s < 0.75f) s = 0.75f;  // (4:3: bars above and below in a taller window)
    if (s > 2) s = 2;          // (32:9)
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
// drawing on it) are to fill a wider one as well; in a less wide picture, where all pieces get smaller, the ones as high
// as it (456 units) are to stay so.
// nw4r::lyt::Pane: its link in its parent's list at 8, its children's list at 0x20 (count, first, last), its place at
// 0x58, its scale at 0x70, its size at 0x78, where its origin is at 0xEA (0 1 2: left, center, right; plus 0 3 6: top,
// center, bottom), its flags at 0xEB (4: it keeps its shape), its name at 0xEC
#define WIDE_PANES 256
typedef struct { float size, at, set_size, set_at; } Side;  // (its own, and as last set)
static struct { uint64_t pane; Side w, h; } wide[WIDE_PANES];
static void side_grow(Side *s, bool fresh, float *size, float *at, float by, int origin) {
    if (fresh || *size != s->set_size) s->size = *size, s->at = *at;
    else if (*at != s->set_at) s->at = *at;
    *size = s->set_size = s->size * by;
    *at = s->set_at = origin == 1 ? s->at : s->at * by;
}
static void widen_pane(uint64_t pane, float shape) {
    float *x = (float *)(uintptr_t)(pane + 0x58), *w = (float *)(uintptr_t)(pane + 0x78);
    uint32_t h = (uint32_t)(pane >> 3) * 2654435761u >> 24, i = h, at = h;
    do {
        if (wide[i].pane == pane || !wide[i].pane) { at = i; break; }
        i = (i + 1) % WIDE_PANES;
    } while (i != h);
    bool fresh = wide[at].pane != pane;
    wide[at].pane = pane;
    uint8_t origin = *(uint8_t *)(uintptr_t)(pane + 0xEA);
    float own = fresh || *w != wide[at].w.set_size ? *w : wide[at].w.size, high = fresh || w[1] != wide[at].h.set_size ? w[1] : wide[at].h.size;
    side_grow(&wide[at].w, fresh, &w[0], &x[0], fmaxf(1, fminf(own, 832) * shape / own), origin % 3);
    side_grow(&wide[at].h, fresh, &w[1], &x[1], high >= 440 && shape < 1 ? 1 / shape : 1, origin / 3);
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
        if (log && !known) LOG("[layout] as wide as the picture: %s (%.0f units, %.0f high)\n", (const char *)(uintptr_t)(pane + 0xEC), w, *(float *)(uintptr_t)(pane + 0x7C));
        if (shape != 1 || known) widen_pane(pane, shape);
    }
    for (uint32_t i = 0; i < kids && i < 256 && at && depth < 12; i++, at = *(uint64_t *)(uintptr_t)at) widen_panes(at - 8, shape, scale, keeps, depth + 1);
}
uint32_t rt_layout_adjust(uint32_t bits);
uint32_t rt_layout_adjust_of(uint32_t bits, uint64_t manager) {
    uint64_t lay = *(uint64_t *)(uintptr_t)(manager + 8), root = lay ? *(uint64_t *)(uintptr_t)(lay + 0x20) : 0;
    static bool widened;
    float shape = picture_shape();
    if (root && (shape != 1 || widened)) widened = true, widen_panes(root, shape, 1, false, 0);
    return rt_layout_adjust(bits);
}
// How far the pieces are squeezed sideways, and (rt_layout_adjust_y) up and down: in a picture less wide than 16:9 they
// get smaller with it, so a row of them as wide as a 16:9 one still fits
uint32_t rt_layout_adjust(uint32_t bits) { return f2b(b2f(bits) / fmaxf(picture_shape(), 1)); }
uint32_t rt_layout_adjust_y(uint32_t bits) { return f2b(b2f(bits) * fminf(picture_shape(), 1)); }
uint32_t rt_layout_squeeze(uint32_t bits) { return f2b(b2f(bits) / picture_shape()); }  // (sideways only, whatever the shape)
uint32_t rt_screen_aspect(uint32_t bits) { return f2b(b2f(bits) * picture_shape()); }

// CameraContext::setFovy: the camera's field of view, up and down, in degrees: what 16:9 shows sideways stays in a less
// wide picture. rt_fovy_own: and back, for the game to keep one it sets again later
static uint32_t fovy_times(uint32_t bits, float k) { return f2b(atanf(tanf(b2f(bits) * (float)M_PI / 360) * k) * 360 / (float)M_PI); }
uint32_t rt_fovy(uint32_t bits) { float s = picture_shape(); return s < 1 ? fovy_times(bits, 1 / s) : bits; }
uint32_t rt_fovy_own(uint32_t bits) { float s = picture_shape(); return s < 1 ? fovy_times(bits, s) : bits; }

// A model made to cover the 16:9 picture: its 3x4 matrix's sideways axis made as much longer as the picture is wider, or
// its upward one as the picture is taller
void rt_widen_matrix(uint64_t m) {
    float *f = (float *)(uintptr_t)m, s = picture_shape();
    if (s >= 1) f[0] *= s, f[4] *= s, f[8] *= s;
    else f[1] /= s, f[5] /= s, f[9] /= s;
}
