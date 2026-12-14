// Button prompts of the device in use. Both games write their buttons as characters of one icon font (PictureFont.brfnt),
// the same in all languages; its sheets reach the GPU as textures of 256 x 256, nine icons each. The sheets with buttons
// and sticks are known by their contents, and those places get the sign of what the player has that button on (signs.c).
// So do pictures of a single button - the A that waits in a corner of what someone says, the stick beside the camera -
// and those of Joy-Cons, on the help page and in the guides on tilting and shaking (pictures.c). Again whenever the
// device, the bindings or a setting change.
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "../hle/game.h"
#include "../input_bind.h"
#include "guest.h"
#include "renderer.h"
#include "signs.h"
#include "tape.h"

// ================================================================== the sheets
// Their icons: sheet * 9 + place. Super Mario Galaxy, Super Mario Galaxy 2. (Those for jumping, aiming and tilting
// are unused ones, put into the messages by runtime/hle/messages.c, where the games have a B or a Joy-Con. The signs of
// a Joy-Con held sideways stay: only the page on two players has them, with its picture)
enum { SIZE = 256 };
typedef struct { uint8_t icon, what; } Place;  // (what: signs.h)
enum { PLACES = 24 };
static const Place k_places[2][PLACES] = {
    {{16, BIND_A}, {71, BIND_A}, {17, SIGN_JUMP}, {72, BIND_B}, {18, BIND_X}, {73, BIND_X}, {74, BIND_Y}, {75, BIND_L}, {76, BIND_R}, {41, BIND_ZL},
     {77, BIND_ZL}, {78, BIND_ZR}, {40, BIND_PLUS}, {79, BIND_PLUS}, {39, BIND_MINUS}, {80, BIND_MINUS}, {35, SIGN_RSTICK},
     {81, SIGN_LSTICK}, {82, SIGN_RSTICK}, {86, SIGN_SHAKE}, {85, SIGN_AIM}, {84, SIGN_TILT}},
    {{16, BIND_A}, {95, BIND_A}, {17, SIGN_JUMP}, {96, BIND_B}, {18, BIND_X}, {97, BIND_X}, {98, BIND_Y}, {99, BIND_L}, {100, BIND_R}, {41, BIND_ZL},
     {101, BIND_ZL}, {102, BIND_ZR}, {40, BIND_PLUS}, {103, BIND_PLUS}, {39, BIND_MINUS}, {104, BIND_MINUS}, {35, SIGN_RSTICK},
     {105, SIGN_LSTICK}, {106, SIGN_RSTICK}, {110, SIGN_SHAKE}, {19, SIGN_SHAKE}, {109, SIGN_AIM}, {108, SIGN_TILT}},
};
static const struct { uint64_t hash; uint8_t game, sheet; } k_sheets[] = {
    {0x41e5eae1d95cf8c9, 0, 1}, {0xd62c8937ab1261c9, 2, 2}, {0x1c8bb70efd68269a, 0, 3}, {0x9233de51e2b47acc, 2, 4}, {0x1961b9c2795eb431, 0, 7},
    {0xe8405fc0e327ae72, 0, 8}, {0x3c065de44fe6d9b1, 0, 9}, {0x487ded2198ca3e0a, 1, 1}, {0x836800d4050fc0d1, 1, 3}, {0xb302b06c7a44fc1b, 1, 10},
    {0x376a5003a9cee709, 1, 11}, {0xcac967d5ccd513cb, 1, 12},
};  // (game 2: the same in both)
// Pictures of a single button: what they measure, and the middle and radius of its disc
static const struct { uint64_t hash; uint8_t size, what; float x, y, r; } k_buttons[] = {
    {0xc252f9242eb3add2, 115, BIND_A, 57.5f, 58, 47.4f}, {0x83926f30780a6bac, 96, BIND_A, 48, 48, 42.6f}, {0xb8a7e8577f5d4611, 115, BIND_A, 57.5f, 58, 47.4f},
    {0x9893bae99a05809d, 96, BIND_A, 48, 48, 42.6f}, {0x84d80ce9577f3a97, 48, BIND_A, 24.5f, 23.5f, 19.8f},
    {0x26a9d64336c57c1e, 115, SIGN_RSTICK, 57.5f, 61, 45}};
// ... and of Joy-Cons
static const struct { uint64_t hash; uint16_t w, h; uint8_t picture; int8_t pose; bool pressed; } k_pictures[] = {
    // the help page: each Joy-Con, and seen from above
    {0x2549f8f8e14c5d4d, 112, 304, PICTURE_LEFT, -1, false}, {0x4a1fef37de2bf414, 112, 304, PICTURE_RIGHT, -1, false}, {0xfb3dd200401aad5f, 112, 304, PICTURE_RIGHT, -1, false},
    {0x2f42f9644ebe2117, 112, 88, PICTURE_TOP_LEFT, -1, false}, {0xdc7cc7f5fb4e2092, 112, 88, PICTURE_TOP_RIGHT, -1, false},
    // star balls: held up, leaned left, right and ahead, and the thumb off A and on it
    {0x4e152f996eac6cd0, 307, 461, PICTURE_STICK_AND_JUMP, -1, false}, {0xc077ace0542d46d9, 307, 461, PICTURE_STICK_AND_JUMP, -1, false},
    {0x324e94f22d73dd70, 307, 461, PICTURE_STICK_AND_JUMP, -1, false}, {0x72359f908e2cb5b4, 307, 461, PICTURE_STICK_AND_JUMP, -1, false},
    {0x57733a1daa4fac06, 307, 461, PICTURE_STICK_AND_JUMP, SIGN_LEFT, false}, {0x525e7b76a569bcc3, 307, 461, PICTURE_STICK_AND_JUMP, SIGN_RIGHT, false},
    {0xf5a25768edad0188, 307, 461, PICTURE_STICK_AND_JUMP, SIGN_UP, false}, {0x2a6a40a741d44b77, 307, 461, PICTURE_STICK_AND_JUMP, -1, false},
    {0xf1ec08fd774a31e2, 307, 461, PICTURE_STICK_AND_JUMP, -1, true},
    // rays and gliders: held level, turned left and right, and down
    {0x90215d7075a5da32, 307, 461, PICTURE_STICK, -1, false}, {0x74be25220c65411c, 307, 461, PICTURE_STICK, -1, false}, {0x0d2249d2b7297a2f, 307, 461, PICTURE_STICK, -1, false},
    {0x29e46d07faf6b773, 307, 461, PICTURE_STICK, SIGN_LEFT, false}, {0x94cde86a27c8c7ee, 307, 461, PICTURE_STICK, SIGN_LEFT, false},
    {0x47c1ba431373127c, 307, 461, PICTURE_STICK, SIGN_RIGHT, false}, {0xdea410363cfb69ff, 307, 461, PICTURE_STICK, SIGN_UP, false},
    // shaken
    {0xf47e25a4248de348, 307, 307, PICTURE_SPIN, -1, false}, {0xefef11c0a5f93bf0, 307, 307, PICTURE_SPIN, -1, false}, {0xbb6665416a6f88d6, 307, 307, PICTURE_SPIN, -1, true},
    {0xc1bc8f623d69fbad, 307, 307, PICTURE_SPIN, -1, true}, {0x664b77fcc317cfba, 307, 307, PICTURE_SPIN, -1, true}, {0x145709a1f6220382, 307, 307, PICTURE_SPIN, -1, true}};
enum { SHEETS = sizeof k_sheets / sizeof *k_sheets, BUTTONS = sizeof k_buttons / sizeof *k_buttons, PICTURES = sizeof k_pictures / sizeof *k_pictures,
       ALL = SHEETS + BUTTONS + PICTURES, TRACKED = 96, LARGEST = 307 * 461 };
static uint8_t *originals[ALL];  // as the game has them
static void size_of(int at, uint32_t *w, uint32_t *h) {
    if (at < SHEETS) *w = *h = SIZE;
    else if (at < SHEETS + BUTTONS) *w = *h = k_buttons[at - SHEETS].size;
    else *w = k_pictures[at - SHEETS - BUTTONS].w, *h = k_pictures[at - SHEETS - BUTTONS].h;
}
static uint64_t hash_of(int at) { return at < SHEETS ? k_sheets[at].hash : at < SHEETS + BUTTONS ? k_buttons[at - SHEETS].hash : k_pictures[at - SHEETS - BUTTONS].hash; }
static struct { GuestImage *img; int at; uint32_t made; } tracked[TRACKED];
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static uint8_t *pixels(const GuestImage *g, VkSubresourceLayout *l) {
    GuestMem *m = g->mem ? vk_guest_get((uint64_t)g->mem) : NULL;
    if (!m || !m->ptr || g->at < m->at) return NULL;
    vkGetImageSubresourceLayout(g_vk.dev, g->img, &(VkImageSubresource){VK_IMAGE_ASPECT_COLOR_BIT, 0, 0}, l);
    return m->ptr + (g->at - m->at) + l->offset;
}
void vk_prompts_upload(GuestImage *from, GuestImage *to, const VkImageCopy *r) {
    const uint32_t w = r->extent.width, h = r->extent.height;
    if (r->dstSubresource.mipLevel || r->srcOffset.x || r->srcOffset.y || to->w != w || to->h != h || from->format != VK_FORMAT_R8G8B8A8_UNORM) return;
    bool size = false;
    for (int i = 0; i < ALL && !size; i++) {
        uint32_t a, b;
        size_of(i, &a, &b);
        size = a == w && b == h;
    }
    VkSubresourceLayout l;
    const uint8_t *p = size ? pixels(from, &l) : NULL;
    if (!p) return;
    uint8_t *px = malloc((size_t)w * h * 4);
    if (!px) return;
    uint64_t v = 0xcbf29ce484222325ull;
    for (uint32_t y = 0; y < h; y++) {
        memcpy(px + y * w * 4, p + (uint64_t)y * l.rowPitch, w * 4);
        for (uint32_t x = 0; x < w; x++) {
            uint32_t one;
            memcpy(&one, px + (y * w + x) * 4, 4);
            v = (v ^ one) * 0x100000001b3ull;
        }
    }
    int at = -1;
    for (int i = 0; i < ALL; i++) if (hash_of(i) == v) at = i;
    static const char *see;
    static bool asked;
    if (!asked) asked = true, see = getenv("LARECOMP_PROMPTS_SEE");
    if (see && at < 0 && w != SIZE) {  // (test) those of these sizes it doesn't know -> <folder>/<w>x<h>_<hash>.png
        char path[600];
        SDL_snprintf(path, sizeof path, "%s/%ux%u_%016llx.png", see, w, h, (unsigned long long)v);
        vk_save_png(path, px, w, h);
    }
    pthread_mutex_lock(&lock);
    for (int i = 0; i < TRACKED; i++) if (tracked[i].img == to) tracked[i].img = NULL;  // (something else is in it now)
    if (at >= 0) {
        if (!originals[at]) originals[at] = px, px = NULL;
        for (int i = 0; i < TRACKED; i++)
            if (!tracked[i].img) { tracked[i].img = to, tracked[i].at = at, tracked[i].made = 0; break; }
    }
    pthread_mutex_unlock(&lock);
    free(px);
}

// ================================================================== what goes into them
static const uint8_t *game_icon(void *ctx, int what) {  // the game's own icon for that, if its sheet has come by
    const int sheet = *(int *)ctx, game = k_sheets[sheet].game == 2 ? 0 : k_sheets[sheet].game;
    for (int g = game; g < (k_sheets[sheet].game == 2 ? 2 : game + 1); g++)
        for (int i = 0; i < PLACES; i++) {
            const Place p = k_places[g][i];
            if (!p.icon || (p.what != what && !(p.what == SIGN_JUMP && what == BIND_B))) continue;  // (it was a B)
            for (int k = 0; k < SHEETS; k++)
                if ((k_sheets[k].game == g || k_sheets[k].game == 2) && k_sheets[k].sheet == p.icon / 9 && originals[k])
                    return originals[k] + (p.icon % 9 / 3 * SIGN_H * SIZE + p.icon % 3 * SIGN_W) * 4;
        }
    return NULL;
}
static void fill(uint8_t *px, int at, const SignsState *s) {  // px: the original
    uint32_t w, h;
    size_of(at, &w, &h);
    if (at < SHEETS) {
        for (int g = 0; g < 2; g++) {
            if (k_sheets[at].game != 2 && k_sheets[at].game != g) continue;
            for (int k = 0; k < PLACES; k++) {
                const Place p = k_places[g][k];
                if (!p.icon || p.icon / 9 != k_sheets[at].sheet) continue;
                const Canvas c = {px, SIZE, SIZE, 1, (float)(p.icon % 3 * SIGN_W), (float)(p.icon % 9 / 3 * SIGN_H), false};
                sign_draw(&c, s, p.what, game_icon, &at);
            }
        }
    } else if (at < SHEETS + BUTTONS) {
        __typeof__(&*k_buttons) b = &k_buttons[at - SHEETS];
        // (the game's own A is right for a Switch's and an Xbox controller's, and its stick for any)
        const bool own = s->icons != SIGNS_KEYS && (b->what != BIND_A || (s->icons != SIGNS_PLAYSTATION && sign_is_a(s)));
        if (own) return;
        const float zoom = b->r / 34;
        const Canvas c = {px, (int)w, (int)h, zoom, b->x - 41.7f * zoom, b->y - 42.5f * zoom, b->what == BIND_A};
        memset(px, 0, (size_t)w * h * 4);
        sign_draw(&c, s, b->what, NULL, NULL);
    } else {
        __typeof__(&*k_pictures) p = &k_pictures[at - SHEETS - BUTTONS];
        const Canvas c = {px, (int)w, (int)h, 1, 0, 0, false};
        sign_picture(&c, s, p->picture, p->pose, p->pressed, strcmp(game_info()->id, "smg2") ? 0x00AFFF : 0x38D6AC);
    }
}

// ================================================================== into the textures
// (Sent and not waited for: the GPU may be a frame behind. A slot is free again once its fence says so)
enum { SLOTS = 4 };
static struct { VkBuffer buf; VkDeviceMemory mem; void *at; VkCommandBuffer cb; VkFence fence; bool busy; } slots[SLOTS];
static void slot_free(int i) {
    if (!slots[i].busy) return;
    VK_CHECK(vkWaitForFences(g_vk.dev, 1, &slots[i].fence, VK_TRUE, UINT64_MAX));
    VK_CHECK(vkResetFences(g_vk.dev, 1, &slots[i].fence));
    slots[i].busy = false;
}
static void write_image(VkImage img, const uint8_t *rgba, uint32_t w, uint32_t h) {
    static VkCommandPool pool;
    static int next;
    const int i = next++ % SLOTS;
    if (!pool) {
        VkCommandPoolCreateInfo pi = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, .queueFamilyIndex = g_vk.qfam};
        VK_CHECK(vkCreateCommandPool(g_vk.dev, &pi, NULL, &pool));
    }
    __typeof__(&*slots) s = &slots[i];
    if (!s->buf) {
        VkBufferCreateInfo bi = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = LARGEST * 4, .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT};
        VK_CHECK(vkCreateBuffer(g_vk.dev, &bi, NULL, &s->buf));
        VkMemoryRequirements mr;
        vkGetBufferMemoryRequirements(g_vk.dev, s->buf, &mr);
        VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size,
                                   .memoryTypeIndex = vk_mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, 0)};
        VK_CHECK(vkAllocateMemory(g_vk.dev, &ai, NULL, &s->mem));
        VK_CHECK(vkBindBufferMemory(g_vk.dev, s->buf, s->mem, 0));
        VK_CHECK(vkMapMemory(g_vk.dev, s->mem, 0, VK_WHOLE_SIZE, 0, &s->at));
        VkCommandBufferAllocateInfo ci = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = pool, .commandBufferCount = 1};
        VK_CHECK(vkAllocateCommandBuffers(g_vk.dev, &ci, &s->cb));
        VkFenceCreateInfo fi = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        VK_CHECK(vkCreateFence(g_vk.dev, &fi, NULL, &s->fence));
    }
    slot_free(i);
    memcpy(s->at, rgba, (size_t)w * h * 4);
    VkCommandBufferBeginInfo bi = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    VK_CHECK(vkBeginCommandBuffer(s->cb, &bi));
    vk_full_barrier(s->cb);
    VkBufferImageCopy r = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {w, h, 1}};
    vkCmdCopyBufferToImage(s->cb, s->buf, img, VK_IMAGE_LAYOUT_GENERAL, 1, &r);
    vk_full_barrier(s->cb);
    VK_CHECK(vkEndCommandBuffer(s->cb));
    VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &s->cb};
    vk_queue_lock();
    VK_CHECK(vkQueueSubmit(g_vk.queue, 1, &si, s->fence));
    vk_queue_unlock();
    s->busy = true;
}
void vk_prompts_image_gone(GuestImage *g) {
    pthread_mutex_lock(&lock);
    for (int i = 0; i < TRACKED; i++) {
        if (tracked[i].img != g) continue;
        tracked[i].img = NULL;
        for (int k = 0; k < SLOTS; k++) slot_free(k);  // (it may still be written to)
    }
    pthread_mutex_unlock(&lock);
}

void vk_prompts_frame(void) {  // (each of the game's frames, once it's submitted)
    static SignsState was;
    static uint32_t version = 1;
    SignsState is;
    signs_state(&is);
    if (memcmp(&is, &was, sizeof is)) {
        static const char *const names[] = {"", "a Switch controller's", "an Xbox controller's", "a PlayStation controller's", "the keyboard's"};
        if (is.icons != was.icons) LOG("[prompts] %s buttons\n", names[is.icons]);
        was = is, version++;
    }
    // (a few a frame: all of them take some 30 ms, and a change of device in play would be felt)
    const uint64_t begun = SDL_GetTicksNS();
    int n = 0;
    pthread_mutex_lock(&lock);
    for (int i = 0; i < TRACKED && n < SLOTS && SDL_GetTicksNS() - begun < 1500000; i++) {
        if (!tracked[i].img || tracked[i].made == version) continue;
        n++;
        static uint8_t px[LARGEST * 4];
        uint32_t w, h;
        size_of(tracked[i].at, &w, &h);
        memcpy(px, originals[tracked[i].at], (size_t)w * h * 4);
        fill(px, tracked[i].at, &is);
        write_image(tracked[i].img->img, px, w, h);
        tracked[i].made = version;
    }
    pthread_mutex_unlock(&lock);
}
