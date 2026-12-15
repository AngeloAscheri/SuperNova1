// Internal resolution. The game draws at three times the Wii's size (1920x1080, in a 1920x1584 frame buffer, with smaller
// copies of it for bloom, water and the like). Behind its back the targets get twins of another size: what it draws
// into a target goes into the twin, what samples the target samples the twin, and viewports, scissors and copies are
// scaled on the way. Width and height have scales of their own: in an ultrawide window the game's squeezed picture
// (runtime/hle/picture.c) has a pixel for every one of the window's.
//
// Twins are made as a framebuffer first uses an image (textures it only samples have none). Small targets - the bloom's
// steps, below MIN_W wide - stay as they are: their blurs are made for that size. The shaders ask no size of a target
// but in their indirect texturing, which spirv.c gives the game's own.
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../settings.h"
#include "guest.h"
#include "vk.h"

#define MIN_W 400
#define BASE_W 1920
#define BASE_H 1080

static float g_sx = 1, g_sy = 1;
static uint32_t g_gen = 1;  // the scale's number: a twin of another is made again
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

// The picture's size in the window (pixels); from the presenting thread between two frames
void vk_scale_set(float w, float h) {
    float lines = h;
    switch (g_settings.res_mode) {
    case RES_FIXED: lines = (float)g_settings.res_lines; break;
    case RES_Q75: lines = h * 0.75f; break;
    case RES_Q50: lines = h * 0.5f; break;
    default: break;
    }
    {   // (test) LARECOMP_SCALE=<n>: n times the game's 1080 lines
        static float forced = -1;
        if (forced < 0) forced = getenv("LARECOMP_SCALE") ? (float)atof(getenv("LARECOMP_SCALE")) : 0;
        if (forced > 0) lines = forced * BASE_H;
    }
    if (h <= 0 || w <= 0) return;
    if (lines < 180) lines = 180;
    float wide = lines * w / h;
    // (its frame buffer is 1584 lines for 1080 of picture: that must fit the GPU's largest image)
    float max = (float)g_vk.props.limits.maxImageDimension2D, over = fmaxf(wide / max, lines * 1584 / 1080 / max);
    if (over > 1) wide /= over, lines /= over;
    float sx = roundf(wide) / BASE_W, sy = roundf(lines) / BASE_H;
    if (fabsf(sx - g_sx) < 1e-4f && fabsf(sy - g_sy) < 1e-4f) return;
    LOG("[scale] rendering at %.0fx%.0f (%.2fx, %.2fx the game's; the picture is %.0fx%.0f in the window)\n", sx * BASE_W, sy * BASE_H, sx, sy, w, h);
    pthread_mutex_lock(&lock);
    g_sx = sx, g_sy = sy, g_gen++;
    pthread_mutex_unlock(&lock);
}

// ---- memory of twins gone, kept for the next of the same kind (the game makes and frees its copies' textures often)
typedef struct { VkImage img; VkDeviceMemory mem; VkFormat format; VkImageUsageFlags usage; uint32_t w, h; uint64_t frame; } Spare;
#define SPARES 64
static Spare spares[SPARES];
uint64_t renderer_present_count(void);

static void spare_free(Spare *s) {
    if (s->img) vkDestroyImage(g_vk.dev, s->img, NULL), vkFreeMemory(g_vk.dev, s->mem, NULL);
    *s = (Spare){0};
}
static void twin_retire(GuestImage *g) {  // (lock held) not reused or freed for a few frames: the GPU may still read it
    if (!g->twin) return;
    Spare *to = NULL;
    for (int i = 0; i < SPARES; i++)
        if (!spares[i].img) { to = &spares[i]; break; }
    if (!to) {
        to = &spares[0];
        for (int i = 1; i < SPARES; i++)
            if (spares[i].frame < to->frame) to = &spares[i];
        if (renderer_present_count() < to->frame + 8) vk_idle();
        spare_free(to);
    }
    *to = (Spare){g->twin, g->twin_mem, g->format, g->usage, g->tw, g->th, renderer_present_count()};
    g->twin = VK_NULL_HANDLE, g->twin_mem = VK_NULL_HANDLE;
}

static bool is_depth(VkFormat f) { return f == VK_FORMAT_D24_UNORM_S8_UINT || f == VK_FORMAT_D32_SFLOAT_S8_UINT || f == VK_FORMAT_D32_SFLOAT || f == VK_FORMAT_D16_UNORM; }

static void twin_make(GuestImage *g) {  // (lock held)
    uint32_t w = (uint32_t)lroundf((float)g->w * g_sx), h = (uint32_t)lroundf((float)g->h * g_sy);
    if (!w) w = 1;
    if (!h) h = 1;
    if (g->twin && g->tw == w && g->th == h) { g->gen = g_gen; return; }
    twin_retire(g);
    uint64_t now = renderer_present_count();
    for (int i = 0; i < SPARES; i++) {
        Spare *s = &spares[i];
        if (!s->img || now < s->frame + 4) continue;
        if (s->format == g->format && s->usage == g->usage && s->w == w && s->h == h) {
            g->twin = s->img, g->twin_mem = s->mem, g->tw = w, g->th = h, g->gen = g_gen;
            *s = (Spare){0};
            return;
        }
        if (now > s->frame + 600) spare_free(s);  // (ten seconds unused)
    }
    VkImageCreateInfo ii = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = g->format,
                            .flags = is_depth(g->format) ? 0 : VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT, .extent = {w, h, 1}, .mipLevels = 1,
                            .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL,
                            .usage = g->usage | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT};
    VK_CHECK(vkCreateImage(g_vk.dev, &ii, NULL, &g->twin));
    VkMemoryRequirements mr;
    vkGetImageMemoryRequirements(g_vk.dev, g->twin, &mr);
    VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size,
                               .memoryTypeIndex = vk_mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0)};
    if (ai.memoryTypeIndex == UINT32_MAX) ai.memoryTypeIndex = vk_mem_type(mr.memoryTypeBits, 0, 0);
    vk_guest_image_made(g->twin, g->format);
    VK_CHECK(vkAllocateMemory(g_vk.dev, &ai, NULL, &g->twin_mem));
    VK_CHECK(vkBindImageMemory(g_vk.dev, g->twin, g->twin_mem, 0));
    vk_guest_image_bound(g->twin);
    g->tw = w, g->th = h, g->gen = g_gen;
}

void vk_scale_image_gone(GuestImage *g) {
    pthread_mutex_lock(&lock);
    twin_retire(g);
    pthread_mutex_unlock(&lock);
}

// ---- views: the twin's, made as they're asked for; views of twins gone are destroyed a few frames later
typedef struct { VkImageView v; VkFramebuffer f; uint64_t frame; } Dead;
static Dead *dead;
static uint32_t ndead, dead_cap;
static void bury(VkImageView v, VkFramebuffer f) {
    if (!v && !f) return;
    if (ndead == dead_cap) dead = realloc(dead, (dead_cap = dead_cap ? dead_cap * 2 : 64) * sizeof *dead);
    if (!dead) FATAL("out of memory\n");
    dead[ndead++] = (Dead){v, f, renderer_present_count()};
}
void vk_scale_frame(void) {  // (each presented frame)
    pthread_mutex_lock(&lock);
    uint64_t now = renderer_present_count();
    for (uint32_t i = 0; i < ndead;) {
        if (now < dead[i].frame + 8) { i++; continue; }
        if (dead[i].f) vkDestroyFramebuffer(g_vk.dev, dead[i].f, NULL);
        if (dead[i].v) vkDestroyImageView(g_vk.dev, dead[i].v, NULL);
        dead[i] = dead[--ndead];
    }
    pthread_mutex_unlock(&lock);
}

static VkImageView twin_view(GuestView *v) {  // (lock held; v->img has a twin)
    if (v->twin && v->twin_of == v->img->twin) return v->twin;
    bury(v->twin, VK_NULL_HANDLE);
    VkImageViewCreateInfo ci = v->ci;
    ci.pNext = NULL;
    ci.image = v->img->twin;
    ci.subresourceRange.baseMipLevel = 0, ci.subresourceRange.levelCount = 1;
    ci.subresourceRange.baseArrayLayer = 0, ci.subresourceRange.layerCount = 1;
    VK_CHECK(vkCreateImageView(g_vk.dev, &ci, NULL, &v->twin));
    v->twin_of = v->img->twin;
    return v->twin;
}
void vk_scale_view_gone(GuestView *v) {
    pthread_mutex_lock(&lock);
    bury(v->twin, VK_NULL_HANDLE);
    pthread_mutex_unlock(&lock);
}
// A view in a descriptor: the twin's where there is one
VkImageView vk_scale_view(VkImageView view) {
    const VkImageView pack = vk_texpack_view(view);  // (a texture pack's picture in its place: texpack.c)
    if (pack) return pack;
    GuestView *v = vk_guest_get((uint64_t)view);
    if (!v || !v->img || !v->img->twin) return view;
    pthread_mutex_lock(&lock);
    VkImageView t = v->img->twin ? twin_view(v) : view;
    pthread_mutex_unlock(&lock);
    return t;
}

// ---- framebuffers
// The framebuffer a pass draws into, and its size over the game's
VkFramebuffer vk_scale_framebuffer(VkFramebuffer fb, float *kx, float *ky) {
    *kx = *ky = 1;
    GuestFb *f = vk_guest_get((uint64_t)fb);
    if (!f || f->w < MIN_W) return fb;
    pthread_mutex_lock(&lock);
    bool had = f->twin != VK_NULL_HANDLE, want = fabsf(g_sx - 1) > 1e-4f || fabsf(g_sy - 1) > 1e-4f;
    for (uint32_t i = 0; i < f->n; i++) had |= f->view[i] && f->view[i]->img && f->view[i]->img->twin;
    if (!want && !had) { pthread_mutex_unlock(&lock); return fb; }
    bool same = f->twin != VK_NULL_HANDLE;
    VkImageView at[4];
    for (uint32_t i = 0; i < f->n && i < 4; i++) {
        GuestView *v = f->view[i];
        if (!v || !v->img) { pthread_mutex_unlock(&lock); return fb; }  // (not tracked: as it is)
        if (!v->img->twin || v->img->gen != g_gen) twin_make(v->img);
        at[i] = twin_view(v);
        same &= at[i] == f->twin_view[i];
    }
    uint32_t w = f->view[0]->img->tw, h = f->view[0]->img->th;
    if (!same) {
        bury(VK_NULL_HANDLE, f->twin);
        VkFramebufferCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, .renderPass = f->pass, .attachmentCount = f->n,
                                      .pAttachments = at, .width = w, .height = h, .layers = 1};
        VK_CHECK(vkCreateFramebuffer(g_vk.dev, &ci, NULL, &f->twin));
        memcpy(f->twin_view, at, sizeof at);
    }
    *kx = (float)w / (float)f->w, *ky = (float)h / (float)f->h;
    VkFramebuffer t = f->twin;
    pthread_mutex_unlock(&lock);
    return t;
}
void vk_scale_framebuffer_gone(GuestFb *f) {
    pthread_mutex_lock(&lock);
    bury(VK_NULL_HANDLE, f->twin);
    pthread_mutex_unlock(&lock);
}

// ---- copies
static void blit(VkCommandBuffer cb, VkImage from, uint32_t fw, uint32_t fh, VkImage to, uint32_t tw, uint32_t th) {
    VkImageBlit r = {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .srcOffsets = {{0, 0, 0}, {(int32_t)fw, (int32_t)fh, 1}},
                     .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .dstOffsets = {{0, 0, 0}, {(int32_t)tw, (int32_t)th, 1}}};
    vkCmdBlitImage(cb, from, VK_IMAGE_LAYOUT_GENERAL, to, VK_IMAGE_LAYOUT_GENERAL, 1, &r, VK_FILTER_LINEAR);
}
static void note(const char *what, const GuestImage *g) {
    static _Atomic int n;
    if (n++ < 12) LOG("[scale] %s (%ux%u, format %d)\n", what, g->w, g->h, g->format);
}
// Before the game copies out of an image: what was drawn into its twin, at the game's size
void vk_scale_copy_from(VkCommandBuffer cb, VkImage img) {
    GuestImage *g = vk_guest_get((uint64_t)img);
    if (!g || !g->twin) return;
    if (is_depth(g->format)) { note("a depth buffer is read at another size", g); return; }
    note("a target is copied", g);
    blit(cb, g->twin, g->tw, g->th, g->img, g->w, g->h);
    vk_full_barrier(cb);
}
// After it has copied into one
void vk_scale_copy_to(VkCommandBuffer cb, VkImage img) {
    GuestImage *g = vk_guest_get((uint64_t)img);
    if (!g || !g->twin || is_depth(g->format)) return;
    note("a target is filled by a copy", g);
    vk_full_barrier(cb);
    blit(cb, g->img, g->w, g->h, g->twin, g->tw, g->th);
}

// The picture the game presents: its twin's view when it has one
VkImageView vk_scale_presented(VkImage img, VkImageView own, VkFormat format) {
    GuestImage *g = vk_guest_get((uint64_t)img);
    if (!g || !g->twin) return own;
    static VkImage of[8];
    static VkImageView view[8];
    static int at;
    for (int i = 0; i < 8; i++)
        if (of[i] == g->twin && view[i]) return view[i];
    at = (at + 1) % 8;
    pthread_mutex_lock(&lock);
    bury(view[at], VK_NULL_HANDLE);
    pthread_mutex_unlock(&lock);
    VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = g->twin, .viewType = VK_IMAGE_VIEW_TYPE_2D,
                                .format = format, .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    VK_CHECK(vkCreateImageView(g_vk.dev, &vi, NULL, &view[at]));
    of[at] = g->twin;
    return view[at];
}
