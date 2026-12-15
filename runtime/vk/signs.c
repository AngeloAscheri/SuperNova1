// The signs of buttons, sticks and keys, for what the player plays with and as they have it bound: the games' own icon
// where it fits, else one drawn in its style - white with a black rim, the sign on it gray.
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "../input_bind.h"
#include "../paths.h"
#include "../settings.h"
#include "signs.h"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#include "../../third_party/imgui/imstb_truetype.h"
#pragma clang diagnostic pop

_Static_assert(BIND_PAD_COUNT == 16 && BIND_KEY_COUNT == 24 && BIND_KEY_COUNT <= SIGN_LSTICK, "SignsState holds the bindings; their signs come first");

bool input_keys_in_use(void);  // runtime/hle/input.c
int input_pad_type(void);
bool motion_gyro_on(void);     // runtime/hle/motion.c
bool motion_stick_tilts(void);

static const uint32_t BLACK = 0, WHITE = 0xFFFFFF, GRAY = 0x616161, BLUE = 0x0A9BF5;

// ================================================================== what's being played with
static int family(int type) {
    switch (type) {
    case SDL_GAMEPAD_TYPE_PS3: case SDL_GAMEPAD_TYPE_PS4: case SDL_GAMEPAD_TYPE_PS5: return SIGNS_PLAYSTATION;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return SIGNS_SWITCH;
    default: return SIGNS_XBOX;
    }
}
void signs_state(SignsState *s) {
    const int set = g_settings.button_icons, type = input_pad_type();
    memset(s, 0, sizeof *s);
    s->pad = set && set != SIGNS_KEYS ? set : family(type);
    s->icons = set ? set : input_keys_in_use() || type < 0 ? SIGNS_KEYS : s->pad;
    s->face = g_settings.face_buttons, s->gyro = motion_gyro_on(), s->tilt = motion_stick_tilts();
    memcpy(s->on_pad, g_bind_pad, sizeof s->on_pad), memcpy(s->on_key, g_bind_key, sizeof s->on_key);
}

// ================================================================== drawing
static void over(uint8_t *p, uint32_t rgb, float a) {  // that color over it, by a
    if (a <= 0) return;
    const float was = (float)p[3] / 255, now = a + was * (1 - a);
    for (int i = 0; i < 3; i++) p[i] = (uint8_t)lroundf(((float)(rgb >> (16 - i * 8) & 255) * a + (float)p[i] * was * (1 - a)) / now);
    p[3] = (uint8_t)lroundf(now * 255);
}
static float box(float x, float y, float x0, float y0, float x1, float y1, float tl, float tr, float br, float bl) {  // how far outside, with rounded corners
    const float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, r = x < cx ? (y < cy ? tl : bl) : (y < cy ? tr : br);
    const float dx = fabsf(x - cx) - (x1 - x0) / 2 + r, dy = fabsf(y - cy) - (y1 - y0) / 2 + r;
    return fminf(fmaxf(dx, dy), 0) + sqrtf(fmaxf(dx, 0) * fmaxf(dx, 0) + fmaxf(dy, 0) * fmaxf(dy, 0)) - r;
}
static float line(float x, float y, float x0, float y0, float x1, float y1, float w) {
    const float dx = x1 - x0, dy = y1 - y0, l = dx * dx + dy * dy, t = l > 0 ? fmaxf(0, fminf(1, ((x - x0) * dx + (y - y0) * dy) / l)) : 0;
    return sqrtf((x - x0 - t * dx) * (x - x0 - t * dx) + (y - y0 - t * dy) * (y - y0 - t * dy)) - w;
}
static float away(const Form *f, float x, float y) {
    const float *v = f->v;
    switch (f->kind) {
    case FORM_BOX: return box(x, y, v[0], v[1], v[2], v[3], v[4], v[4], v[4], v[4]);
    case FORM_DISC: return sqrtf((x - v[0]) * (x - v[0]) + (y - v[1]) * (y - v[1])) - v[2];
    case FORM_LINE: return line(x, y, v[0], v[1], v[2], v[3], v[4]);
    case FORM_ARROW: {  // (three edges, each half the size from its middle)
        const float dx = x - v[0], dy = y - v[1];
        const int way = (int)v[3];
        const float ahead = way == SIGN_UP ? -dy : way == SIGN_DOWN ? dy : way == SIGN_LEFT ? -dx : dx, side = fabsf(way <= SIGN_DOWN ? dx : dy);
        return fmaxf(-ahead, side * 0.866f + ahead * 0.5f) - v[2] / 2;
    }
    }
    return 1;
}
static void reach(const Form *f, float b[4]) {  // the box it's in
    const float *v = f->v;
    const float r = f->kind == FORM_BOX ? 0 : f->kind == FORM_LINE ? v[4] : v[2];
    const bool two = f->kind == FORM_BOX || f->kind == FORM_LINE;
    b[0] = fminf(v[0], two ? v[2] : v[0]) - r, b[1] = fminf(v[1], two ? v[3] : v[1]) - r;
    b[2] = fmaxf(v[0], two ? v[2] : v[0]) + r, b[3] = fmaxf(v[1], two ? v[3] : v[1]) + r;
}
void sign_paint(const Canvas *c, const Form *f, int n, float grow, uint32_t rgb) { sign_paint_soft(c, f, n, grow, rgb, 0); }
void sign_paint_soft(const Canvas *c, const Form *f, int n, float grow, uint32_t rgb, float soft) {
    float b[4] = {1e9f, 1e9f, -1e9f, -1e9f};
    for (int i = 0; i < n; i++) {
        float q[4];
        reach(&f[i], q);
        b[0] = fminf(b[0], q[0]), b[1] = fminf(b[1], q[1]), b[2] = fmaxf(b[2], q[2]), b[3] = fmaxf(b[3], q[3]);
    }
    const float more = fmaxf(grow, 0);
    const int x0 = (int)fmaxf(0, floorf(c->left + (b[0] - more) * c->zoom) - 1), x1 = (int)fminf((float)c->w, ceilf(c->left + (b[2] + more) * c->zoom) + 1);
    const int y0 = (int)fmaxf(0, floorf(c->top + (b[1] - more) * c->zoom) - 1), y1 = (int)fminf((float)c->h, ceilf(c->top + (b[3] + more) * c->zoom) + 1);
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) {
            const float u = ((float)x + 0.5f - c->left) / c->zoom, v = ((float)y + 0.5f - c->top) / c->zoom;
            float d = 1e9f;
            for (int i = 0; i < n; i++) {
                const float e = away(&f[i], u, v), near = soft > 0 ? fmaxf(0, soft - fabsf(d - e)) / soft : 0;
                d = fminf(d, e) - near * near * soft / 4;
            }
            over(c->px + (y * c->w + x) * 4, rgb, fmaxf(0, fminf(1, 0.5f - (d - grow) * c->zoom)));
        }
}
static stbtt_fontinfo font;  // (the interface's thread draws signs, and the game's)
static bool font_there;
static void load_font(void) {
    char path[1200];
    size_t n = 0;
    void *d = rt_resource("Baloo2-SemiBold.ttf", "third_party/fonts/Baloo2/Baloo2-SemiBold.ttf", path, sizeof path) ? SDL_LoadFile(path, &n) : NULL;
    font_there = d && stbtt_InitFont(&font, d, 0);
}
void sign_text(const Canvas *c, const char *t, float mx, float my, float size, float most, uint32_t rgb) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, load_font);
    if (!font_there) return;
    const size_t len = strlen(t);
    float k, w = 0;
    for (;; size -= 1) {  // (in the sign's pixels, then in the picture's)
        k = stbtt_ScaleForPixelHeight(&font, size * 1.25f), w = 0;
        for (size_t i = 0; i < len; i++) { int a, b; stbtt_GetCodepointHMetrics(&font, t[i], &a, &b); w += (float)a * k; }
        if (w < most || size < 7) break;
    }
    float x = c->left + (mx - w / 2) * c->zoom;
    const float base = c->top + (my + size * 0.30f) * c->zoom;
    k *= c->zoom;
    for (size_t i = 0; i < len; i++) {
        int gw, gh, gx, gy, a, b;
        uint8_t *g = stbtt_GetCodepointBitmapSubpixel(&font, k, k, x - floorf(x), base - floorf(base), t[i], &gw, &gh, &gx, &gy);
        for (int v = 0; g && v < gh; v++)
            for (int u = 0; u < gw; u++) {
                const int px = (int)floorf(x) + gx + u, py = (int)floorf(base) + gy + v;
                if (px >= 0 && py >= 0 && px < c->w && py < c->h && g[v * gw + u]) over(c->px + (py * c->w + px) * 4, rgb, (float)g[v * gw + u] / 255);
            }
        stbtt_FreeBitmap(g, NULL);
        stbtt_GetCodepointHMetrics(&font, t[i], &a, &b);
        x += (float)a * k;
    }
}

// ================================================================== a button's icon
typedef enum { CIRCLE, SHOULDER_L, SHOULDER_R, TRIGGER_L, TRIGGER_R, KEY, MOUSE } Shape;
typedef enum { NO_SIGN, CROSS, RING, SQUARE, TRIANGLE, LINES, WINDOWS, RAYS, LEFT_BUTTON, RIGHT_BUTTON, MIDDLE_BUTTON, NO_BUTTON } Sign;
static float outside(Shape s, float x, float y) {
    switch (s) {
    case CIRCLE: return sqrtf((x - 41.7f) * (x - 41.7f) + (y - 42.5f) * (y - 42.5f)) - 34;
    case SHOULDER_L: return box(x, y, 7, 11, 77, 73, 22, 4, 4, 4);
    case SHOULDER_R: return box(x, y, 7, 11, 77, 73, 4, 22, 4, 4);
    case TRIGGER_L: return box(x, y, 7, 8, 77, 77, 32, 11, 4, 4);
    case TRIGGER_R: return box(x, y, 7, 8, 77, 77, 11, 32, 4, 4);
    case KEY: return box(x, y, 7, 8, 77, 77, 13, 13, 13, 13);
    case MOUSE: return box(x, y, 18, 6, 66, 79, 24, 24, 22, 22);
    }
    return 1;
}
static bool on_sign(Sign s, float x, float y) {
    const float u = x - 41.7f, v = y - 42.5f;
    switch (s) {
    case CROSS: return fminf(line(u, v, -13, -13, 13, 13, 3), line(u, v, -13, 13, 13, -13, 3)) < 0;
    case RING: return fabsf(sqrtf(u * u + v * v) - 14.5f) < 3;
    case SQUARE: return fabsf(box(u, v, -13.5f, -13.5f, 13.5f, 13.5f, 1, 1, 1, 1)) < 3;
    case TRIANGLE: return fminf(fminf(line(u, v, 0, -17, 16.5f, 11, 3), line(u, v, 0, -17, -16.5f, 11, 3)), line(u, v, -16.5f, 11, 16.5f, 11, 3)) < 0;
    case LINES: return fabsf(u) < 15 && (fabsf(v) < 2.6f || fabsf(fabsf(v) - 10.5f) < 2.6f);
    case WINDOWS: {  // (a window before another)
        const float front = box(u, v, -7, -5, 15, 13, 2, 2, 2, 2), back = box(u, v, -15, -13, 7, 5, 2, 2, 2, 2);
        return fabsf(front) < 2.3f || (fabsf(back) < 2.3f && front > 0);
    }
    case RAYS: return fminf(fminf(line(u, v, 0, -4, 0, -16, 2.4f), line(u, v, -6, -1, -15, -10, 2.4f)), line(u, v, 6, -1, 15, -10, 2.4f)) < 0 || (fabsf(u) < 13 && fabsf(v - 12) < 2.4f);
    case LEFT_BUTTON: case RIGHT_BUTTON: case MIDDLE_BUTTON: case NO_BUTTON: {
        if (fabsf(y - 38) < 1.5f || (fabsf(u - 0.3f) < 1.5f && y < 38)) return true;
        if (s == NO_BUTTON) return false;
        if (outside(MOUSE, x, y) > -7 || y > 34) return s == MIDDLE_BUTTON && box(u, v, -5, -24, 5, -8, 5, 5, 5, 5) < 0;
        return s == LEFT_BUTTON ? u < -3 : s == RIGHT_BUTTON ? u > 3 : box(u, v, -5, -24, 5, -8, 5, 5, 5, 5) < 0;
    }
    default: return false;
    }
}
static void draw_icon(const Canvas *c, Shape s, Sign sign, const char *t) {  // (in place of what's there)
    const int x0 = (int)fmaxf(0, c->left), x1 = (int)fminf((float)c->w, ceilf(c->left + SIGN_W * c->zoom));
    const int y0 = (int)fmaxf(0, c->top), y1 = (int)fminf((float)c->h, ceilf(c->top + SIGN_H * c->zoom));
    for (int y = c->shaded ? 0 : y0; y < (c->shaded ? c->h : y1); y++)
        for (int x = c->shaded ? 0 : x0; x < (c->shaded ? c->w : x1); x++) {
            float in = 0, white = 0, gray = 0;
            const float light = c->shaded ? 254 - 37 * fmaxf(0, fminf(1, ((float)y - c->top) / c->zoom / SIGN_H)) : 255;
            for (int k = 0; k < 16; k++) {  // (sixteen samples)
                const float u = ((float)x + ((float)(k % 4) + 0.5f) / 4 - c->left) / c->zoom, v = ((float)y + ((float)(k / 4) + 0.5f) / 4 - c->top) / c->zoom;
                const float d = outside(s, u, v);
                in += d < 0, white += d < -4, gray += d < -4 && on_sign(sign, u, v);
            }
            uint8_t *p = c->px + (y * c->w + x) * 4;
            p[3] = (uint8_t)(in * 255 / 16);
            p[0] = p[1] = p[2] = in > 0 ? (uint8_t)(((white - gray) * light + gray * 97) / in) : 0;
        }
    if (!t) return;
    const size_t len = strlen(t);
    sign_text(c, t, 41.7f, s == SHOULDER_L || s == SHOULDER_R ? 42 : 43.5f, len == 1 ? 58 : len == 2 ? 44 : len == 3 ? 37 : 32, 59, GRAY);  // (as large as fits)
}
static void clear(const Canvas *c) {  // a sign's place, emptied
    const int x0 = (int)fmaxf(0, c->left), x1 = (int)fminf((float)c->w, ceilf(c->left + SIGN_W * c->zoom));
    const int y0 = (int)fmaxf(0, c->top), y1 = (int)fminf((float)c->h, ceilf(c->top + SIGN_H * c->zoom));
    if (c->shaded) { memset(c->px, 0, (size_t)c->w * (size_t)c->h * 4); return; }
    for (int y = y0; y < y1; y++) if (x1 > x0) memset(c->px + (y * c->w + x0) * 4, 0, (size_t)(x1 - x0) * 4);
}

// ================================================================== keys
static void key_name(int key, char t[8]) {
    static const struct { int key; const char *name; } shorts[] = {
        {SDL_SCANCODE_LSHIFT, "Shift"}, {SDL_SCANCODE_RSHIFT, "Shift"}, {SDL_SCANCODE_LCTRL, "Ctrl"}, {SDL_SCANCODE_RCTRL, "Ctrl"}, {SDL_SCANCODE_LALT, "Alt"},
        {SDL_SCANCODE_RALT, "Alt"}, {SDL_SCANCODE_ESCAPE, "Esc"}, {SDL_SCANCODE_BACKSPACE, "Bksp"}, {SDL_SCANCODE_RETURN, "Enter"}, {SDL_SCANCODE_KP_ENTER, "Enter"},
        {SDL_SCANCODE_SPACE, "Space"}, {SDL_SCANCODE_TAB, "Tab"}, {SDL_SCANCODE_CAPSLOCK, "Caps"}, {SDL_SCANCODE_DELETE, "Del"}, {SDL_SCANCODE_INSERT, "Ins"},
        {SDL_SCANCODE_PAGEUP, "PgUp"}, {SDL_SCANCODE_PAGEDOWN, "PgDn"}, {BIND_WHEEL_UP, "Whl+"}, {BIND_WHEEL_DOWN, "Whl-"}, {BIND_MOUSE_X1, "M4"}, {BIND_MOUSE_X2, "M5"},
        {BIND_MOUSE_LEFT, "M1"}, {BIND_MOUSE_RIGHT, "M2"}, {BIND_MOUSE_MIDDLE, "M3"}};
    SDL_snprintf(t, 8, "%s", key ? bind_key_label(key) : "-");
    for (size_t i = 0; i < sizeof shorts / sizeof *shorts; i++) if (shorts[i].key == key) SDL_snprintf(t, 8, "%s", shorts[i].name);
    for (char *c = t; *c; c++) if ((unsigned char)*c > 126) *c = '?';
}
static int key_arrow(int key) {
    return key == SDL_SCANCODE_UP ? SIGN_UP : key == SDL_SCANCODE_DOWN ? SIGN_DOWN : key == SDL_SCANCODE_LEFT ? SIGN_LEFT : key == SDL_SCANCODE_RIGHT ? SIGN_RIGHT : -1;
}
void sign_cap(const Canvas *c, float x0, float y0, float x1, float y1, int key, bool down) {
    const float r = fminf(6, (y1 - y0) / 4);
    const Form f = {FORM_BOX, {x0, y0, x1, y1, r}};
    const uint32_t ink = down ? WHITE : GRAY;
    sign_paint(c, &f, 1, 0, BLACK);
    sign_paint(c, &f, 1, -2.6f, down ? BLUE : WHITE);
    if (key_arrow(key) >= 0) {
        const int way = key_arrow(key);
        const float s = (y1 - y0) * 0.36f, off = s * 0.25f;  // (its middle, not its point of balance)
        const Form a = {FORM_ARROW, {(x0 + x1) / 2 + (way == SIGN_LEFT ? off : way == SIGN_RIGHT ? -off : 0), (y0 + y1) / 2 + (way == SIGN_UP ? off : way == SIGN_DOWN ? -off : 0), s, (float)way}};
        sign_paint(c, &a, 1, 0, ink);
        return;
    }
    char t[8];
    key_name(key, t);
    sign_text(c, t, (x0 + x1) / 2, (y0 + y1) / 2 + 0.5f, (y1 - y0) * 0.78f, x1 - x0 - 7, ink);
}
void sign_keys(const Canvas *c, const int16_t keys[4], int down) {
    static const float at[4][2] = {{28.2f, 13}, {28.2f, 41}, {0.7f, 41}, {55.7f, 41}};
    for (int i = 0; i < 4; i++) sign_cap(c, at[i][0], at[i][1], at[i][0] + 27, at[i][1] + 27.5f, keys[i], i == down);
}
static void key_icon(const Canvas *c, int key) {
    if (key == BIND_MOUSE_LEFT) { draw_icon(c, MOUSE, LEFT_BUTTON, NULL); return; }
    if (key == BIND_MOUSE_RIGHT) { draw_icon(c, MOUSE, RIGHT_BUTTON, NULL); return; }
    if (key == BIND_MOUSE_MIDDLE) { draw_icon(c, MOUSE, MIDDLE_BUTTON, NULL); return; }
    const int way = key_arrow(key);
    if (way >= 0) {
        draw_icon(c, KEY, NO_SIGN, NULL);
        const Form a = {FORM_ARROW, {41.7f + (way == SIGN_LEFT ? 6 : way == SIGN_RIGHT ? -6 : 0), 42.5f + (way == SIGN_UP ? 6 : way == SIGN_DOWN ? -6 : 0), 24, (float)way}};
        sign_paint(c, &a, 1, 0, GRAY);
        return;
    }
    char t[8];
    key_name(key, t);
    draw_icon(c, KEY, NO_SIGN, t);
}

// ================================================================== controllers
static void copy(const Canvas *c, const uint8_t *from) {
    const int x = (int)c->left, y = (int)c->top;
    for (int i = 0; i < SIGN_H; i++) memmove(c->px + ((y + i) * c->w + x) * 4, from + i * 256 * 4, SIGN_W * 4);
}
static uint8_t face_letter(int host, int icons, int face) {  // what a face button has printed on it, as the Switch's button of that name
    static const uint8_t switch_button[] = {[SDL_GAMEPAD_BUTTON_EAST] = BIND_A, [SDL_GAMEPAD_BUTTON_SOUTH] = BIND_B, [SDL_GAMEPAD_BUTTON_NORTH] = BIND_X, [SDL_GAMEPAD_BUTTON_WEST] = BIND_Y};
    if (icons != SIGNS_SWITCH && face == FACE_NINTENDO)  // (by place: what that controller has printed there)
        host = host == SDL_GAMEPAD_BUTTON_EAST ? SDL_GAMEPAD_BUTTON_SOUTH : host == SDL_GAMEPAD_BUTTON_SOUTH ? SDL_GAMEPAD_BUTTON_EAST
             : host == SDL_GAMEPAD_BUTTON_NORTH ? SDL_GAMEPAD_BUTTON_WEST : SDL_GAMEPAD_BUTTON_NORTH;
    return switch_button[host];
}
int sign_letter(const SignsState *s, int host) { return face_letter(host, s->pad, s->face); }
bool sign_is_a(const SignsState *s) {
    return s->icons != SIGNS_KEYS && s->on_pad[BIND_A] <= SDL_GAMEPAD_BUTTON_NORTH && face_letter(s->on_pad[BIND_A], s->icons, s->face) == BIND_A;
}
// A PlayStation face button as its controller has it: a dark button in a white ring, its symbol in its own color (Cross
// blue, Circle red, Square pink, Triangle green)
static void ps_face_icon(const Canvas *c, Sign sign) {
    static const uint8_t color[][3] = {[CROSS] = {124, 160, 240}, [RING] = {255, 102, 102}, [SQUARE] = {226, 142, 214}, [TRIANGLE] = {64, 222, 176}};
    const int x0 = (int)fmaxf(0, c->left), x1 = (int)fminf((float)c->w, ceilf(c->left + SIGN_W * c->zoom));
    const int y0 = (int)fmaxf(0, c->top), y1 = (int)fminf((float)c->h, ceilf(c->top + SIGN_H * c->zoom));
    for (int y = c->shaded ? 0 : y0; y < (c->shaded ? c->h : y1); y++)
        for (int x = c->shaded ? 0 : x0; x < (c->shaded ? c->w : x1); x++) {
            float in = 0, rgb[3] = {0, 0, 0};
            const float shade = c->shaded ? 1 - 0.18f * fmaxf(0, fminf(1, ((float)y - c->top) / c->zoom / SIGN_H)) : 1;
            for (int k = 0; k < 16; k++) {  // (sixteen samples)
                const float u = ((float)x + ((float)(k % 4) + 0.5f) / 4 - c->left) / c->zoom, v = ((float)y + ((float)(k / 4) + 0.5f) / 4 - c->top) / c->zoom;
                const float d = outside(CIRCLE, u, v);
                if (d >= 0) continue;
                in++;
                const float face = 40 * shade;  // (the button: near black)
                const uint8_t *col = d < -7 && on_sign(sign, u, v) ? color[sign] : NULL;
                for (int ch = 0; ch < 3; ch++) rgb[ch] += d > -3 ? 0 : d > -7 ? 255 * shade : col ? col[ch] * shade : face;
            }
            uint8_t *p = c->px + (y * c->w + x) * 4;
            p[3] = (uint8_t)(in * 255 / 16);
            for (int ch = 0; ch < 3; ch++) p[ch] = in > 0 ? (uint8_t)(rgb[ch] / in) : 0;
        }
}
static void letter_icon(const Canvas *c, int b, int icons, const uint8_t *own) {
    static const Sign signs[] = {[BIND_A] = CROSS, [BIND_B] = RING, [BIND_X] = SQUARE, [BIND_Y] = TRIANGLE};
    static const char *const letters[] = {[BIND_A] = "A", [BIND_B] = "B", [BIND_X] = "X", [BIND_Y] = "Y"};
    const bool ps = icons == SIGNS_PLAYSTATION;
    if (own) copy(c, own);
    else if (ps) ps_face_icon(c, signs[b]);
    else draw_icon(c, CIRCLE, NO_SIGN, letters[b]);
}
static void pad_icon(const Canvas *c, int host, int icons, int face, SignOwn *own, void *ctx) {  // (host: a face button is the place a Switch controller has it)
    const bool ps = icons == SIGNS_PLAYSTATION;
    if (host <= SDL_GAMEPAD_BUTTON_NORTH) {
        const uint8_t b = face_letter(host, icons, face);
        letter_icon(c, b, icons, !ps && own ? own(ctx, b) : NULL);
        return;
    }
    static const struct { int host, button; Shape shape; const char *name[3]; } others[] = {
        {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, BIND_L, SHOULDER_L, {"L", "LB", "L1"}}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, BIND_R, SHOULDER_R, {"R", "RB", "R1"}},
        {PADB_LTRIGGER, BIND_ZL, TRIGGER_L, {"ZL", "LT", "L2"}}, {PADB_RTRIGGER, BIND_ZR, TRIGGER_R, {"ZR", "RT", "R2"}},
        {SDL_GAMEPAD_BUTTON_LEFT_STICK, -1, CIRCLE, {"LS", "LS", "L3"}}, {SDL_GAMEPAD_BUTTON_RIGHT_STICK, -1, CIRCLE, {"RS", "RS", "R3"}}};
    for (size_t i = 0; i < sizeof others / sizeof *others; i++) {
        if (others[i].host != host) continue;
        const uint8_t *o = icons == SIGNS_SWITCH && others[i].button >= 0 && own ? own(ctx, others[i].button) : NULL;
        if (o) copy(c, o);
        else draw_icon(c, others[i].shape, NO_SIGN, others[i].name[icons - SIGNS_SWITCH]);
        return;
    }
    if (host == SDL_GAMEPAD_BUTTON_START || host == SDL_GAMEPAD_BUTTON_BACK) {
        const bool start = host == SDL_GAMEPAD_BUTTON_START;
        const uint8_t *o = icons == SIGNS_SWITCH && own ? own(ctx, start ? BIND_PLUS : BIND_MINUS) : NULL;
        if (o) copy(c, o);
        else if (icons == SIGNS_SWITCH) draw_icon(c, CIRCLE, NO_SIGN, start ? "+" : "-");
        else draw_icon(c, CIRCLE, start ? LINES : ps ? RAYS : WINDOWS, NULL);
        return;
    }
    if (host >= SDL_GAMEPAD_BUTTON_DPAD_UP && host <= SDL_GAMEPAD_BUTTON_DPAD_RIGHT) {  // the cross, that arm dark
        static const float ends[4][2] = {{0, -20}, {0, 20}, {-20, 0}, {20, 0}};  // (SDL's order is up, down, left, right)
        const Form cross[2] = {{FORM_BOX, {31, 10, 52.4f, 75, 4}}, {FORM_BOX, {9.2f, 31.8f, 74.2f, 53.2f, 4}}};
        const float *e = ends[host - SDL_GAMEPAD_BUTTON_DPAD_UP];
        const Form arm = {FORM_DISC, {41.7f + e[0], 42.5f + e[1], 6.5f}};
        clear(c);
        sign_paint(c, cross, 2, 0, BLACK), sign_paint(c, cross, 2, -4, WHITE), sign_paint(c, &arm, 1, 0, GRAY);
        return;
    }
    draw_icon(c, CIRCLE, NO_SIGN, "Btn");  // (paddles and the like)
}
static void draw_stick(const Canvas *c, const char *t) {  // as the games': seen a little from below
    const Form foot = {FORM_DISC, {41.7f, 46.5f, 34}}, top = {FORM_DISC, {41.7f, 40, 34}}, cap = {FORM_DISC, {41.7f, 40, 24.5f}};
    clear(c);
    sign_paint(c, &foot, 1, 0, BLACK), sign_paint(c, &top, 1, 0, BLACK), sign_paint(c, &top, 1, -4, WHITE);
    sign_paint(c, &cap, 1, 0, BLACK), sign_paint(c, &cap, 1, -3, WHITE);
    if (t) sign_text(c, t, 41.7f, 41, 34, 40, GRAY);
}
static void draw_pad(const Canvas *c, int icons) {  // the whole controller
    static const Form xbox[] = {{FORM_BOX, {13, 20, 70.4f, 52, 14}}, {FORM_LINE, {21, 38, 14.5f, 61, 10}}, {FORM_LINE, {62.4f, 38, 68.9f, 61, 10}}},
                      dual[] = {{FORM_BOX, {12, 19, 71.4f, 47, 12}}, {FORM_LINE, {19, 32, 13.5f, 63, 9.5f}}, {FORM_LINE, {64.4f, 32, 69.9f, 63, 9.5f}}};
    static const Form on_xbox[] = {{FORM_DISC, {25, 34, 5.6f}}, {FORM_DISC, {50.5f, 46, 5.6f}}, {FORM_BOX, {31, 39.5f, 35, 52.5f, 1}}, {FORM_BOX, {26.5f, 44, 39.5f, 48, 1}},
                                   {FORM_DISC, {60, 28, 2.5f}}, {FORM_DISC, {60, 39, 2.5f}}, {FORM_DISC, {54.5f, 33.5f, 2.5f}}, {FORM_DISC, {65.5f, 33.5f, 2.5f}}},
                      on_dual[] = {{FORM_DISC, {32.5f, 45, 5.4f}}, {FORM_DISC, {50.9f, 45, 5.4f}}, {FORM_BOX, {20.2f, 26, 24.2f, 39, 1}}, {FORM_BOX, {15.7f, 30.5f, 28.7f, 34.5f, 1}},
                                   {FORM_DISC, {61.2f, 27, 2.5f}}, {FORM_DISC, {61.2f, 38, 2.5f}}, {FORM_DISC, {55.7f, 32.5f, 2.5f}}, {FORM_DISC, {66.7f, 32.5f, 2.5f}},
                                   {FORM_BOX, {33, 23.5f, 50.4f, 34, 2.5f}}};
    const bool ps = icons == SIGNS_PLAYSTATION;
    clear(c);
    sign_paint(c, ps ? dual : xbox, 3, 0, BLACK);
    sign_paint(c, ps ? dual : xbox, 3, -4, WHITE);
    sign_paint(c, ps ? on_dual : on_xbox, ps ? 9 : 8, 0, GRAY);
}

// ================================================================== a sign
void sign_draw(const Canvas *c, const SignsState *s, int what, SignOwn *own, void *ctx) {
    const bool keys = s->icons == SIGNS_KEYS;
    const uint8_t *o;
    if (what >= SIGN_KEY) { key_icon(c, s->on_key[what - SIGN_KEY]); return; }
    if (what >= SIGN_PAD) { pad_icon(c, s->on_pad[what - SIGN_PAD], s->pad, s->face, own, ctx); return; }
    if (what == SIGN_TILT) what = s->tilt ? SIGN_LSTICK : SIGN_AIM;
    if (what == SIGN_SHAKE) what = keys || !s->gyro ? (keys && !s->on_key[BIND_X] ? BIND_Y : BIND_X) : SIGN_AIM;  // (the other button that spins: "shake ... or press Y")
    if (what == SIGN_JUMP) what = keys || (s->icons != SIGNS_SWITCH && s->face != FACE_NINTENDO) ? BIND_A : BIND_B;
    if (what < BIND_PAD_COUNT) {
        if (keys) key_icon(c, s->on_key[what]);
        else pad_icon(c, s->on_pad[what], s->icons, s->face, own, ctx);
        return;
    }
    switch (what) {
    case SIGN_LSTICK: case SIGN_RSTICK:
        if (keys) clear(c), sign_keys(c, &s->on_key[what == SIGN_RSTICK ? BIND_RS_UP : BIND_LS_UP], -1);
        else if (own && (o = own(ctx, what))) copy(c, o);
        else draw_stick(c, what == SIGN_RSTICK ? "R" : "L");
        break;
    case SIGN_AIM:
        if (keys) draw_icon(c, MOUSE, NO_BUTTON, NULL);
        else if (s->icons == SIGNS_SWITCH && own && (o = own(ctx, SIGN_SHAKE))) copy(c, o);  // (a Joy-Con)
        else draw_pad(c, s->icons);
        break;
    case SIGN_OK: case SIGN_BACK:
        if (keys) key_icon(c, what == SIGN_OK ? SDL_SCANCODE_RETURN : SDL_SCANCODE_ESCAPE);
        else letter_icon(c, what == SIGN_OK ? BIND_A : BIND_B, s->icons, s->icons != SIGNS_PLAYSTATION && own ? own(ctx, what == SIGN_OK ? BIND_A : BIND_B) : NULL);
        break;
    case SIGN_TAB_LEFT: case SIGN_TAB_RIGHT:
        if (keys) key_icon(c, what == SIGN_TAB_LEFT ? SDL_SCANCODE_Q : SDL_SCANCODE_E);
        else pad_icon(c, what == SIGN_TAB_LEFT ? SDL_GAMEPAD_BUTTON_LEFT_SHOULDER : SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, s->icons, s->face, own, ctx);
        break;
    case SIGN_MENU_HELD: case SIGN_MENU:
        if (keys) key_icon(c, SDL_SCANCODE_F1);
        else pad_icon(c, what == SIGN_MENU ? SDL_GAMEPAD_BUTTON_START : SDL_GAMEPAD_BUTTON_BACK, s->icons, s->face, own, ctx);
        break;
    default: break;
    }
}
void sign_stamp(const Canvas *c, const SignsState *s, int what, float x, float y, float zoom, uint32_t tint) {
    static _Thread_local uint8_t px[256 * 256 * 4];
    const float z = zoom * c->zoom;
    const Canvas t = {px, 256, 256, fminf(z, 3), 0, 0, false};
    memset(px, 0, sizeof px);
    sign_draw(&t, s, what, NULL, NULL);
    const int left = (int)lroundf(c->left + x * c->zoom - 41.7f * t.zoom), top = (int)lroundf(c->top + y * c->zoom - 42.5f * t.zoom);
    for (int v = 0; v < 256; v++)
        for (int u = 0; u < 256; u++) {
            const uint8_t *p = px + (v * 256 + u) * 4;
            if (!p[3] || left + u < 0 || top + v < 0 || left + u >= c->w || top + v >= c->h) continue;
            const uint32_t rgb = (p[0] * (tint >> 16 & 255) / 255) << 16 | (p[1] * (tint >> 8 & 255) / 255) << 8 | p[2] * (tint & 255) / 255;
            over(c->px + ((top + v) * c->w + left + u) * 4, rgb, (float)p[3] / 255);
        }
}
