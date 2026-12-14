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
uint32_t rt_layout_adjust(uint32_t bits) { return f2b(b2f(bits) / picture_shape()); }
uint32_t rt_screen_aspect(uint32_t bits) { return f2b(b2f(bits) * picture_shape()); }
