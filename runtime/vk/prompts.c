// Button prompts of the controller in use. Both games write their buttons as characters of one icon font (PictureFont.brfnt),
// the same in all languages; its sheets reach the GPU as textures of 256 x 256, nine icons each. The sheets with buttons
// are known by their contents, and their buttons' places get the icon of what the player has that button on: the game's
// own where it has one, else one drawn in its style - white with a black rim, the sign gray. Again whenever the
// controller, the bindings or the setting change. The A that waits in a corner of what someone says is a picture of its own.
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "../input_bind.h"
#include "../paths.h"
#include "../settings.h"
#include "guest.h"
#include "renderer.h"
#include "tape.h"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#include "../../third_party/imgui/imstb_truetype.h"
#pragma clang diagnostic pop

bool input_keys_in_use(void);  // runtime/hle/input.c
int input_pad_type(void);

// ================================================================== the sheets
// Where the buttons are: sheet * 9 + place. Super Mario Galaxy, Super Mario Galaxy 2
enum { SIZE = 256, CELL_W = 83, CELL_H = 85 };
typedef struct { uint8_t icon, button; } Place;  // (button: BIND_*)
static const Place k_places[2][18] = {
    {{16, BIND_A}, {71, BIND_A}, {17, BIND_B}, {72, BIND_B}, {18, BIND_X}, {73, BIND_X}, {74, BIND_Y}, {75, BIND_L}, {76, BIND_R}, {41, BIND_ZL},
     {77, BIND_ZL}, {78, BIND_ZR}, {40, BIND_PLUS}, {79, BIND_PLUS}, {39, BIND_MINUS}, {80, BIND_MINUS}},
    {{16, BIND_A}, {95, BIND_A}, {17, BIND_B}, {96, BIND_B}, {18, BIND_X}, {97, BIND_X}, {98, BIND_Y}, {99, BIND_L}, {100, BIND_R}, {41, BIND_ZL},
     {101, BIND_ZL}, {102, BIND_ZR}, {40, BIND_PLUS}, {103, BIND_PLUS}, {39, BIND_MINUS}, {104, BIND_MINUS}},
};
static const struct { uint64_t hash; uint8_t game, sheet; } k_sheets[] = {
    {0x41e5eae1d95cf8c9, 0, 1}, {0xd62c8937ab1261c9, 2, 2}, {0x9233de51e2b47acc, 2, 4}, {0x1961b9c2795eb431, 0, 7}, {0xe8405fc0e327ae72, 0, 8},
    {0x487ded2198ca3e0a, 1, 1}, {0xb302b06c7a44fc1b, 1, 10}, {0x376a5003a9cee709, 1, 11},
};  // (game 2: the same in both)
// Pictures of one button, A: what they measure, and the middle and radius of its disc
static const struct { uint64_t hash; uint8_t size; float x, y, r; } k_pictures[] = {
    {0xc252f9242eb3add2, 115, 57.5f, 58, 47.4f}, {0x83926f30780a6bac, 96, 48, 48, 42.6f}, {0xb8a7e8577f5d4611, 115, 57.5f, 58, 47.4f}, {0x9893bae99a05809d, 96, 48, 48, 42.6f}};
enum { SHEETS = sizeof k_sheets / sizeof *k_sheets, PICTURES = sizeof k_pictures / sizeof *k_pictures, TRACKED = 32 };
static uint8_t *originals[SHEETS + PICTURES];  // as the game has them
static uint32_t size_of(int at) { return at < SHEETS ? SIZE : k_pictures[at - SHEETS].size; }
static struct { GuestImage *img; int sheet; uint32_t made; } tracked[TRACKED];
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static uint8_t *pixels(const GuestImage *g, VkSubresourceLayout *l) {
    GuestMem *m = g->mem ? vk_guest_get((uint64_t)g->mem) : NULL;
    if (!m || !m->ptr || g->at < m->at) return NULL;
    vkGetImageSubresourceLayout(g_vk.dev, g->img, &(VkImageSubresource){VK_IMAGE_ASPECT_COLOR_BIT, 0, 0}, l);
    return m->ptr + (g->at - m->at) + l->offset;
}
void vk_prompts_upload(GuestImage *from, GuestImage *to, const VkImageCopy *r) {
    const uint32_t n = r->extent.width;
    if ((n != SIZE && n != 115 && n != 96) || r->extent.height != n || r->dstSubresource.mipLevel || r->srcOffset.x || r->srcOffset.y ||
        to->w != n || to->h != n || from->format != VK_FORMAT_R8G8B8A8_UNORM) return;
    VkSubresourceLayout l;
    const uint8_t *p = pixels(from, &l);
    if (!p) return;
    uint64_t h = 0xcbf29ce484222325ull;
    for (uint32_t y = 0; y < n; y++) {
        uint32_t row[SIZE];
        memcpy(row, p + (uint64_t)y * l.rowPitch, n * 4);
        for (uint32_t x = 0; x < n; x++) h = (h ^ row[x]) * 0x100000001b3ull;
    }
    int at = -1;
    for (int i = 0; i < SHEETS && n == SIZE; i++) if (k_sheets[i].hash == h) at = i;
    for (int i = 0; i < PICTURES; i++) if (k_pictures[i].size == n && k_pictures[i].hash == h) at = SHEETS + i;
    pthread_mutex_lock(&lock);
    for (int i = 0; i < TRACKED; i++) if (tracked[i].img == to) tracked[i].img = NULL;  // (something else is in it now)
    if (at >= 0) {
        if (!originals[at] && (originals[at] = malloc(n * n * 4)))
            for (uint32_t y = 0; y < n; y++) memcpy(originals[at] + y * n * 4, p + (uint64_t)y * l.rowPitch, n * 4);
        for (int i = 0; i < TRACKED; i++)
            if (!tracked[i].img) { tracked[i].img = to, tracked[i].sheet = at, tracked[i].made = 0; break; }
    }
    pthread_mutex_unlock(&lock);
}
void vk_prompts_image_gone(GuestImage *g) {
    pthread_mutex_lock(&lock);
    for (int i = 0; i < TRACKED; i++) if (tracked[i].img == g) tracked[i].img = NULL;
    pthread_mutex_unlock(&lock);
}

// ================================================================== drawing an icon
// Coordinates are a place's pixels (83 x 85); an icon is 16 samples a pixel. A picture's is drawn larger: zoom pixels
// for each, from (left, top) on, shaded toward its foot as the game's
static struct { float zoom, left, top; int w, h; bool shaded; } to = {1, 0, 0, CELL_W, CELL_H, false};
typedef enum { CIRCLE, SHOULDER_L, SHOULDER_R, TRIGGER_L, TRIGGER_R, KEY, MOUSE } Shape;
typedef enum { NO_SIGN, CROSS, RING, SQUARE, TRIANGLE, LINES, WINDOWS, RAYS, LEFT_BUTTON, RIGHT_BUTTON, MIDDLE_BUTTON } Sign;
static float box(float x, float y, float x0, float y0, float x1, float y1, float tl, float tr, float br, float bl) {  // how far outside, with rounded corners
    const float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, r = x < cx ? (y < cy ? tl : bl) : (y < cy ? tr : br);
    const float dx = fabsf(x - cx) - (x1 - x0) / 2 + r, dy = fabsf(y - cy) - (y1 - y0) / 2 + r;
    return fminf(fmaxf(dx, dy), 0) + sqrtf(fmaxf(dx, 0) * fmaxf(dx, 0) + fmaxf(dy, 0) * fmaxf(dy, 0)) - r;
}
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
static float line(float x, float y, float x0, float y0, float x1, float y1, float w) {
    const float dx = x1 - x0, dy = y1 - y0, t = fmaxf(0, fminf(1, ((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy)));
    return sqrtf((x - x0 - t * dx) * (x - x0 - t * dx) + (y - y0 - t * dy) * (y - y0 - t * dy)) - w;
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
    case LEFT_BUTTON: case RIGHT_BUTTON: case MIDDLE_BUTTON: {
        if (fabsf(y - 38) < 1.5f || (fabsf(u - 0.3f) < 1.5f && y < 38)) return true;
        if (outside(MOUSE, x, y) > -7 || y > 34) return s == MIDDLE_BUTTON && box(u, v, -5, -24, 5, -8, 5, 5, 5, 5) < 0;
        return s == LEFT_BUTTON ? u < -3 : s == RIGHT_BUTTON ? u > 3 : box(u, v, -5, -24, 5, -8, 5, 5, 5, 5) < 0;
    }
    default: return false;
    }
}
static void blend(uint8_t *p, float r, float a) {  // gray r over it, by a
    const float was = (float)p[3] / 255, now = a + was * (1 - a);
    for (int i = 0; i < 3; i++) p[i] = now > 0 ? (uint8_t)lroundf((r * a + (float)p[i] * was * (1 - a)) / now) : 0;
    p[3] = (uint8_t)lroundf(now * 255);
}
static void draw_text(uint8_t *out, const char *t, float middle) {  // out: the place's top left in a sheet
    static stbtt_fontinfo font;
    static int state;
    if (!state) {
        char path[1200];
        size_t n = 0;
        void *d = rt_resource("Baloo2-SemiBold.ttf", "third_party/fonts/Baloo2/Baloo2-SemiBold.ttf", path, sizeof path) ? SDL_LoadFile(path, &n) : NULL;
        state = d && stbtt_InitFont(&font, d, 0) ? 1 : -1;
    }
    if (state < 0) return;
    const size_t len = strlen(t);
    float size = len == 1 ? 58 : len == 2 ? 44 : len == 3 ? 35 : len == 4 ? 29 : 24, k, w = 0;
    for (;; size -= 1) {  // (in the place's pixels, then in the picture's)
        k = stbtt_ScaleForPixelHeight(&font, size * 1.25f), w = 0;
        for (size_t i = 0; i < len; i++) { int a, b; stbtt_GetCodepointHMetrics(&font, t[i], &a, &b); w += (float)a * k; }
        if (w < 62 || size < 12) break;
    }
    float x = to.left + (41.7f - w / 2) * to.zoom;
    const float base = to.top + (middle + size * 0.30f) * to.zoom;
    k *= to.zoom;
    for (size_t i = 0; i < len; i++) {
        int gw, gh, gx, gy, a, b;
        uint8_t *g = stbtt_GetCodepointBitmapSubpixel(&font, k, k, x - floorf(x), base - floorf(base), t[i], &gw, &gh, &gx, &gy);
        for (int v = 0; g && v < gh; v++)
            for (int u = 0; u < gw; u++) {
                const int px = (int)floorf(x) + gx + u, py = (int)floorf(base) + gy + v;
                if (px >= 0 && py >= 0 && px < to.w && py < to.h && g[v * gw + u]) blend(out + (py * SIZE + px) * 4, 97, (float)g[v * gw + u] / 255);
            }
        stbtt_FreeBitmap(g, NULL);
        stbtt_GetCodepointHMetrics(&font, t[i], &a, &b);
        x += (float)a * k;
    }
}
static void draw_icon(uint8_t *out, Shape s, Sign sign, const char *t) {
    for (int y = 0; y < to.h; y++)
        for (int x = 0; x < to.w; x++) {
            float in = 0, white = 0, gray = 0;
            const float light = to.shaded ? 254 - 37 * fmaxf(0, fminf(1, ((float)y - to.top) / to.zoom / CELL_H)) : 255;
            for (int k = 0; k < 16; k++) {
                const float u = ((float)x + ((float)(k % 4) + 0.5f) / 4 - to.left) / to.zoom, v = ((float)y + ((float)(k / 4) + 0.5f) / 4 - to.top) / to.zoom, d = outside(s, u, v);
                in += d < 0, white += d < -4, gray += d < -4 && on_sign(sign, u, v);
            }
            uint8_t *p = out + (y * SIZE + x) * 4;
            p[3] = (uint8_t)(in * 255 / 16);
            p[0] = p[1] = p[2] = in > 0 ? (uint8_t)(((white - gray) * light + gray * 97) / in) : 0;
        }
    if (t) draw_text(out, t, s == SHOULDER_L || s == SHOULDER_R ? 42 : 43.5f);
}

// ================================================================== which icon
enum { SWITCH = 1, XBOX, PLAYSTATION, KEYS };  // (g_settings.button_icons; 0: by what's being played with)
static int icons_now(void) {
    if (g_settings.button_icons) return g_settings.button_icons;
    const int t = input_pad_type();
    if (input_keys_in_use() || t < 0) return KEYS;
    switch (t) {
    case SDL_GAMEPAD_TYPE_PS3: case SDL_GAMEPAD_TYPE_PS4: case SDL_GAMEPAD_TYPE_PS5: return PLAYSTATION;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return SWITCH;
    default: return XBOX;
    }
}
static const uint8_t *game_icon(int sheet, int button) {  // the game's own icon for that button, if its sheet has come by
    if (sheet >= SHEETS) return NULL;
    const int game = k_sheets[sheet].game == 2 ? 0 : k_sheets[sheet].game;
    for (int g = game; g < (k_sheets[sheet].game == 2 ? 2 : game + 1); g++)
        for (int i = 0; i < 18; i++) {
            const Place p = k_places[g][i];
            if (!p.icon || p.button != button) continue;
            for (int k = 0; k < SHEETS; k++)
                if ((k_sheets[k].game == g || k_sheets[k].game == 2) && k_sheets[k].sheet == p.icon / 9 && originals[k])
                    return originals[k] + (p.icon % 9 / 3 * CELL_H * SIZE + p.icon % 3 * CELL_W) * 4;
        }
    return NULL;
}
static void copy_icon(uint8_t *out, const uint8_t *from) {
    for (int y = 0; y < CELL_H; y++) memmove(out + y * SIZE * 4, from + y * SIZE * 4, CELL_W * 4);
}
static void key_icon(uint8_t *out, int key) {
    static const struct { int key; const char *name; } shorts[] = {
        {SDL_SCANCODE_LSHIFT, "Shift"}, {SDL_SCANCODE_RSHIFT, "Shift"}, {SDL_SCANCODE_LCTRL, "Ctrl"}, {SDL_SCANCODE_RCTRL, "Ctrl"}, {SDL_SCANCODE_LALT, "Alt"},
        {SDL_SCANCODE_RALT, "Alt"}, {SDL_SCANCODE_ESCAPE, "Esc"}, {SDL_SCANCODE_BACKSPACE, "Bksp"}, {SDL_SCANCODE_RETURN, "Enter"}, {SDL_SCANCODE_KP_ENTER, "Enter"},
        {SDL_SCANCODE_SPACE, "Space"}, {SDL_SCANCODE_TAB, "Tab"}, {SDL_SCANCODE_CAPSLOCK, "Caps"}, {SDL_SCANCODE_DELETE, "Del"}, {SDL_SCANCODE_INSERT, "Ins"},
        {SDL_SCANCODE_PAGEUP, "PgUp"}, {SDL_SCANCODE_PAGEDOWN, "PgDn"}, {BIND_WHEEL_UP, "Whl+"}, {BIND_WHEEL_DOWN, "Whl-"}, {BIND_MOUSE_X1, "M4"}, {BIND_MOUSE_X2, "M5"}};
    if (key == BIND_MOUSE_LEFT) { draw_icon(out, MOUSE, LEFT_BUTTON, NULL); return; }
    if (key == BIND_MOUSE_RIGHT) { draw_icon(out, MOUSE, RIGHT_BUTTON, NULL); return; }
    if (key == BIND_MOUSE_MIDDLE) { draw_icon(out, MOUSE, MIDDLE_BUTTON, NULL); return; }
    char t[8];
    SDL_snprintf(t, sizeof t, "%s", key ? bind_key_label(key) : "-");
    for (size_t i = 0; i < sizeof shorts / sizeof *shorts; i++) if (shorts[i].key == key) SDL_snprintf(t, sizeof t, "%s", shorts[i].name);
    for (char *c = t; *c; c++) if ((unsigned char)*c > 126) *c = '?';
    draw_icon(out, KEY, NO_SIGN, t);
}
static uint8_t face_letter(int host, int icons) {  // what a face button has printed on it, as the Switch's button of that name
    static const uint8_t switch_button[] = {[SDL_GAMEPAD_BUTTON_EAST] = BIND_A, [SDL_GAMEPAD_BUTTON_SOUTH] = BIND_B, [SDL_GAMEPAD_BUTTON_NORTH] = BIND_X, [SDL_GAMEPAD_BUTTON_WEST] = BIND_Y};
    if (icons != SWITCH && g_settings.face_buttons == FACE_NINTENDO)  // (by place: what that controller has printed there)
        host = host == SDL_GAMEPAD_BUTTON_EAST ? SDL_GAMEPAD_BUTTON_SOUTH : host == SDL_GAMEPAD_BUTTON_SOUTH ? SDL_GAMEPAD_BUTTON_EAST
             : host == SDL_GAMEPAD_BUTTON_NORTH ? SDL_GAMEPAD_BUTTON_WEST : SDL_GAMEPAD_BUTTON_NORTH;
    return switch_button[host];
}
static void make_icon(uint8_t *out, int sheet, int button, int icons) {
    if (icons == KEYS) { key_icon(out, g_bind_key[button]); return; }
    const int host = g_bind_pad[button];  // (a face button: the place a Switch controller has it)
    const bool ps = icons == PLAYSTATION;
    if (host <= SDL_GAMEPAD_BUTTON_NORTH) {
        const uint8_t b = face_letter(host, icons), *own = ps ? NULL : game_icon(sheet, b);
        static const Sign signs[] = {[BIND_A] = CROSS, [BIND_B] = RING, [BIND_X] = SQUARE, [BIND_Y] = TRIANGLE};
        static const char *const letters[] = {[BIND_A] = "A", [BIND_B] = "B", [BIND_X] = "X", [BIND_Y] = "Y"};
        if (own) copy_icon(out, own);
        else draw_icon(out, CIRCLE, ps ? signs[b] : NO_SIGN, ps ? NULL : letters[b]);
        return;
    }
    static const struct { int host, button; Shape shape; const char *name[3]; } others[] = {
        {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, BIND_L, SHOULDER_L, {"L", "LB", "L1"}}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, BIND_R, SHOULDER_R, {"R", "RB", "R1"}},
        {PADB_LTRIGGER, BIND_ZL, TRIGGER_L, {"ZL", "LT", "L2"}}, {PADB_RTRIGGER, BIND_ZR, TRIGGER_R, {"ZR", "RT", "R2"}},
        {SDL_GAMEPAD_BUTTON_LEFT_STICK, -1, CIRCLE, {"LS", "LS", "L3"}}, {SDL_GAMEPAD_BUTTON_RIGHT_STICK, -1, CIRCLE, {"RS", "RS", "R3"}}};
    for (size_t i = 0; i < sizeof others / sizeof *others; i++) {
        if (others[i].host != host) continue;
        const uint8_t *own = icons == SWITCH && others[i].button >= 0 ? game_icon(sheet, others[i].button) : NULL;
        if (own) copy_icon(out, own);
        else draw_icon(out, others[i].shape, NO_SIGN, others[i].name[icons - SWITCH]);
        return;
    }
    if (host == SDL_GAMEPAD_BUTTON_START || host == SDL_GAMEPAD_BUTTON_BACK) {
        const bool start = host == SDL_GAMEPAD_BUTTON_START;
        const uint8_t *own = icons == SWITCH ? game_icon(sheet, start ? BIND_PLUS : BIND_MINUS) : NULL;
        if (own) copy_icon(out, own);
        else draw_icon(out, CIRCLE, start ? LINES : ps ? RAYS : WINDOWS, NULL);
        return;
    }
    char t[8];  // (paddles and the like)
    SDL_snprintf(t, sizeof t, "%s", host >= SDL_GAMEPAD_BUTTON_DPAD_UP && host <= SDL_GAMEPAD_BUTTON_DPAD_RIGHT ? "Pad" : "Btn");
    draw_icon(out, CIRCLE, NO_SIGN, t);
}

// ================================================================== into the textures
static void write_image(VkImage img, const uint8_t *rgba, uint32_t n) {  // (the top left n x n of a sheet's size)
    static VkBuffer buf;
    static VkDeviceMemory mem;
    static void *at;
    static VkCommandPool pool;
    static VkCommandBuffer cb;
    static VkFence fence;
    if (!buf) {
        VkBufferCreateInfo bi = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = SIZE * SIZE * 4, .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT};
        VK_CHECK(vkCreateBuffer(g_vk.dev, &bi, NULL, &buf));
        VkMemoryRequirements mr;
        vkGetBufferMemoryRequirements(g_vk.dev, buf, &mr);
        VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size,
                                   .memoryTypeIndex = vk_mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, 0)};
        VK_CHECK(vkAllocateMemory(g_vk.dev, &ai, NULL, &mem));
        VK_CHECK(vkBindBufferMemory(g_vk.dev, buf, mem, 0));
        VK_CHECK(vkMapMemory(g_vk.dev, mem, 0, VK_WHOLE_SIZE, 0, &at));
        VkCommandPoolCreateInfo pi = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, .queueFamilyIndex = g_vk.qfam};
        VK_CHECK(vkCreateCommandPool(g_vk.dev, &pi, NULL, &pool));
        VkCommandBufferAllocateInfo ci = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = pool, .commandBufferCount = 1};
        VK_CHECK(vkAllocateCommandBuffers(g_vk.dev, &ci, &cb));
        VkFenceCreateInfo fi = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        VK_CHECK(vkCreateFence(g_vk.dev, &fi, NULL, &fence));
    }
    memcpy(at, rgba, SIZE * SIZE * 4);
    VkCommandBufferBeginInfo bi = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    VK_CHECK(vkBeginCommandBuffer(cb, &bi));
    vk_full_barrier(cb);
    VkBufferImageCopy r = {.bufferRowLength = SIZE, .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {n, n, 1}};
    vkCmdCopyBufferToImage(cb, buf, img, VK_IMAGE_LAYOUT_GENERAL, 1, &r);
    vk_full_barrier(cb);
    VK_CHECK(vkEndCommandBuffer(cb));
    VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb};
    vk_queue_lock();
    VK_CHECK(vkQueueSubmit(g_vk.queue, 1, &si, fence));
    vk_queue_unlock();
    VK_CHECK(vkWaitForFences(g_vk.dev, 1, &fence, VK_TRUE, UINT64_MAX));
    VK_CHECK(vkResetFences(g_vk.dev, 1, &fence));
}

void vk_prompts_frame(void) {  // (each of the game's frames, once it's submitted)
    static struct { int icons, face; int16_t pad[BIND_PAD_COUNT], key[BIND_KEY_COUNT]; } was;
    static uint32_t version = 1;
    __typeof__(was) is = {.icons = icons_now(), .face = g_settings.face_buttons};
    memcpy(is.pad, g_bind_pad, sizeof is.pad), memcpy(is.key, g_bind_key, sizeof is.key);
    if (memcmp(&is, &was, sizeof is)) {
        static const char *const names[] = {"", "a Switch controller's", "an Xbox controller's", "a PlayStation controller's", "the keyboard's"};
        if (is.icons != was.icons) LOG("[prompts] %s buttons\n", names[is.icons]);
        was = is, version++;
    }
    if (getenv("LARECOMP_PROMPTS_SHEET") && renderer_present_count() == strtoull(getenv("LARECOMP_PROMPTS_SHEET"), NULL, 10)) {  // (test) all icons -> build/prompts_<n>.png
        static uint8_t all[SIZE * SIZE * 4];
        for (int n = SWITCH; n <= KEYS; n++) {
            memset(all, 0, sizeof all);
            for (int b = 0; b < 9; b++) {
                static const uint8_t which[] = {BIND_A, BIND_B, BIND_Y, BIND_L, BIND_R, BIND_ZL, BIND_ZR, BIND_PLUS, BIND_MINUS};
                make_icon(all + (b / 3 * CELL_H * SIZE + b % 3 * CELL_W) * 4, 1, which[b], n);
            }
            for (int i = 0; i < SIZE * SIZE; i++) all[i * 4 + 3] = all[i * 4 + 3] > 127 ? 255 : all[i * 4 + 3];
            char path[64];
            SDL_snprintf(path, sizeof path, "build/prompts_%d.png", n);
            vk_save_png(path, all, SIZE, SIZE);
        }
    }
    pthread_mutex_lock(&lock);
    for (int i = 0; i < TRACKED; i++) {
        if (!tracked[i].img || tracked[i].made == version) continue;
        const int s = tracked[i].sheet;
        static uint8_t sheet[SIZE * SIZE * 4];
        const uint32_t n = size_of(s);
        for (uint32_t y = 0; y < n; y++) memcpy(sheet + y * SIZE * 4, originals[s] + y * n * 4, n * 4);
        if (s >= SHEETS && (is.icons == KEYS || is.icons == PLAYSTATION || is.pad[BIND_A] > SDL_GAMEPAD_BUTTON_NORTH || face_letter(is.pad[BIND_A], is.icons) != BIND_A)) {
            const float zoom = k_pictures[s - SHEETS].r / 34;
            to.zoom = zoom, to.left = k_pictures[s - SHEETS].x - 41.7f * zoom, to.top = k_pictures[s - SHEETS].y - 42.5f * zoom, to.w = to.h = (int)n, to.shaded = true;
            make_icon(sheet, s, BIND_A, is.icons);
            to.zoom = 1, to.left = to.top = 0, to.w = CELL_W, to.h = CELL_H, to.shaded = false;
        }
        for (int g = 0; g < 2 && s < SHEETS; g++) {
            if (k_sheets[s].game != 2 && k_sheets[s].game != g) continue;
            for (int k = 0; k < 18; k++) {
                const Place p = k_places[g][k];
                if (p.icon && p.icon / 9 == k_sheets[s].sheet) make_icon(sheet + (p.icon % 9 / 3 * CELL_H * SIZE + p.icon % 3 * CELL_W) * 4, s, p.button, is.icons);
            }
        }
        write_image(tracked[i].img->img, sheet, n);
        tracked[i].made = version;
    }
    pthread_mutex_unlock(&lock);
}
