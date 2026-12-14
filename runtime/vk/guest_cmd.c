// The game's command buffers, render passes and image layouts (guest.c has the rest of its Vulkan). The console's driver
// is lenient where others needn't be, and the game relies on it (found with the validation layer, 2026-12-13):
//
// - It records texture copies, barriers and query resets inside its render passes. Vulkan allows none of them there, and
//   NVIDIA's driver lost the device 42 frames in. The pass is ended around them and begun again at the next draw, with a
//   twin of it that keeps what's been drawn (load operations; every attachment is stored). Twins are compatible with the
//   game's pass, so its pipelines and framebuffers stay usable.
// - Its image layouts don't add up: a pass left an image in one layout and the next expected another. Every image is in
//   VK_IMAGE_LAYOUT_GENERAL here, from its first submission on, and each layout the game names is made that.
// - Its barriers name stages that don't go with their accesses: they get all stages.
#include <SDL3/SDL.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "../hle.h"
#include "guest.h"
#include "vk.h"

#define A(type, i) ((type)(uintptr_t)c->x[i])
#define GENERAL VK_IMAGE_LAYOUT_GENERAL

// ================================================================== handle -> data, for command buffers and passes
// (written under the lock; a reader owns the object it looks up, so its entry doesn't change under it)
typedef struct {
    VkRenderPassBeginInfo bi;  // the pass being recorded (its clear values aren't kept: the twin loads)
    bool in_pass, suspended, query;
} CbState;
typedef struct { uint64_t key; void *val; } Slot;
#define SLOTS 8192
static Slot slots[SLOTS];
static pthread_mutex_t slots_lock = PTHREAD_MUTEX_INITIALIZER;

static void *lookup(uint64_t key) {
    uint32_t h = (uint32_t)((key * 0x9E3779B97F4A7C15ull) >> 51);
    for (uint32_t i = 0; i < SLOTS; i++) {
        uint64_t k = __atomic_load_n(&slots[(h + i) % SLOTS].key, __ATOMIC_ACQUIRE);
        if (k == key) return slots[(h + i) % SLOTS].val;
        if (!k) return NULL;
    }
    return NULL;
}
static void remember(uint64_t key, void *val) {  // (entries stay: a handle used again gets its new data)
    pthread_mutex_lock(&slots_lock);
    uint32_t h = (uint32_t)((key * 0x9E3779B97F4A7C15ull) >> 51);
    for (uint32_t i = 0; i < SLOTS; i++) {
        Slot *s = &slots[(h + i) % SLOTS];
        if (s->key && s->key != key) continue;
        s->val = val;
        __atomic_store_n(&s->key, key, __ATOMIC_RELEASE);
        pthread_mutex_unlock(&slots_lock);
        return;
    }
    FATAL("more than %d command buffers and render passes\n", SLOTS);
}
static CbState *cb_state(VkCommandBuffer cb) {
    CbState *s = lookup((uint64_t)(uintptr_t)cb);
    if (!s) remember((uint64_t)(uintptr_t)cb, s = calloc(1, sizeof *s));
    return s;
}

// ================================================================== render passes
static _Atomic uint64_t n_splits, n_passes;
void vk_guest_cmd_stats(uint64_t *passes, uint64_t *splits) { *passes = n_passes, *splits = n_splits; }

GUEST_VK("vkCreateRenderPass", g_vkCreateRenderPass) {
    VkRenderPassCreateInfo ci = *A(const VkRenderPassCreateInfo *, 1);
    VkAttachmentDescription at[8];
    VkSubpassDescription sp[4];
    VkAttachmentReference ref[64];
    uint32_t nref = 0;
    if (ci.attachmentCount > 8 || ci.subpassCount > 4) FATAL("a render pass with %u attachments, %u subpasses\n", ci.attachmentCount, ci.subpassCount);
    for (uint32_t i = 0; i < ci.attachmentCount; i++) {
        at[i] = ci.pAttachments[i];
        at[i].format = vk_guest_format(at[i].format);
        at[i].initialLayout = at[i].finalLayout = GENERAL;
        at[i].storeOp = at[i].stencilStoreOp = VK_ATTACHMENT_STORE_OP_STORE;  // (a split pass goes on from it)
    }
    for (uint32_t i = 0; i < ci.subpassCount; i++) {
        sp[i] = ci.pSubpasses[i];
#define REFS(field, count)                                                                        \
        if (sp[i].field) {                                                                        \
            if (nref + (count) > 64) FATAL("a render pass with too many attachment references\n"); \
            memcpy(ref + nref, sp[i].field, (count) * sizeof *ref);                               \
            for (uint32_t k = 0; k < (count); k++) ref[nref + k].layout = GENERAL;                \
            sp[i].field = ref + nref;                                                             \
            nref += (count);                                                                      \
        }
        REFS(pInputAttachments, sp[i].inputAttachmentCount)
        REFS(pColorAttachments, sp[i].colorAttachmentCount)
        REFS(pResolveAttachments, sp[i].colorAttachmentCount)
        REFS(pDepthStencilAttachment, 1)
#undef REFS
    }
    ci.pAttachments = at;
    ci.pSubpasses = sp;
    VkResult r = vkCreateRenderPass(g_vk.dev, &ci, NULL, A(VkRenderPass *, 3));
    if (r == VK_SUCCESS) {
        VkRenderPass twin = VK_NULL_HANDLE;
        for (uint32_t i = 0; i < ci.attachmentCount; i++) at[i].loadOp = at[i].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        if (ci.subpassCount == 1) r = vkCreateRenderPass(g_vk.dev, &ci, NULL, &twin);
        remember((uint64_t)*A(VkRenderPass *, 3), (void *)twin);
    }
    c->x[0] = (uint32_t)r;
}
GUEST_VK("vkDestroyRenderPass", g_vkDestroyRenderPass) {
    VkRenderPass rp = A(VkRenderPass, 1);
    if (!rp) return;
    VkRenderPass twin = (VkRenderPass)lookup((uint64_t)rp);
    if (twin) vkDestroyRenderPass(g_vk.dev, twin, NULL);
    vkDestroyRenderPass(g_vk.dev, rp, NULL);
}

static void full_barrier(VkCommandBuffer cb) {
    VkMemoryBarrier b = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT,
                         .dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT};
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 1, &b, 0, NULL, 0, NULL);
}

// Before a command a pass can't hold
static void outside(VkCommandBuffer cb) {
    CbState *s = cb_state(cb);
    if (!s->in_pass || s->suspended) return;
    if (s->query) {
        static _Atomic int once;
        if (!once++) LOG("[gvk] a pass split while it counts samples: the count is off\n");
    }
    vkCmdEndRenderPass(cb);
    full_barrier(cb);
    s->suspended = true;
    n_splits++;
}
// Before one that only goes inside
static void inside(VkCommandBuffer cb) {
    CbState *s = cb_state(cb);
    if (!s->suspended) return;
    full_barrier(cb);
    VkRenderPass twin = (VkRenderPass)lookup((uint64_t)s->bi.renderPass);
    if (!twin) FATAL("a render pass with several subpasses was split\n");
    VkRenderPassBeginInfo bi = s->bi;
    bi.renderPass = twin;
    vkCmdBeginRenderPass(cb, &bi, VK_SUBPASS_CONTENTS_INLINE);
    s->suspended = false;
}

GUEST_VK("vkBeginCommandBuffer", g_vkBeginCommandBuffer) {
    VkCommandBuffer cb = A(VkCommandBuffer, 0);
    *cb_state(cb) = (CbState){0};
    c->x[0] = (uint32_t)vkBeginCommandBuffer(cb, A(const VkCommandBufferBeginInfo *, 1));
}
GUEST_VK("vkCmdBeginRenderPass", g_vkCmdBeginRenderPass) {
    VkCommandBuffer cb = A(VkCommandBuffer, 0);
    CbState *s = cb_state(cb);
    const VkRenderPassBeginInfo *bi = A(const VkRenderPassBeginInfo *, 1);
    s->bi = *bi;
    s->bi.pNext = NULL, s->bi.clearValueCount = 0, s->bi.pClearValues = NULL;
    s->in_pass = true, s->suspended = false, s->query = false;
    n_passes++;
    vkCmdBeginRenderPass(cb, bi, A(VkSubpassContents, 2));
}
GUEST_VK("vkCmdEndRenderPass", g_vkCmdEndRenderPass) {
    VkCommandBuffer cb = A(VkCommandBuffer, 0);
    CbState *s = cb_state(cb);
    if (s->in_pass && !s->suspended) {
        vkCmdEndRenderPass(cb);
        full_barrier(cb);  // (what it drew, read by what comes next: the layouts' transitions used to order them)
    }
    s->in_pass = s->suspended = false;
}
GUEST_VK("vkCmdDraw", g_vkCmdDraw) {
    VkCommandBuffer cb = A(VkCommandBuffer, 0);
    inside(cb);
    vkCmdDraw(cb, A(uint32_t, 1), A(uint32_t, 2), A(uint32_t, 3), A(uint32_t, 4));
}
GUEST_VK("vkCmdDrawIndexed", g_vkCmdDrawIndexed) {
    VkCommandBuffer cb = A(VkCommandBuffer, 0);
    inside(cb);
    vkCmdDrawIndexed(cb, A(uint32_t, 1), A(uint32_t, 2), A(uint32_t, 3), (int32_t)c->x[4], A(uint32_t, 5));
}

// ================================================================== queries
GUEST_VK("vkCmdBeginQuery", g_vkCmdBeginQuery) {
    VkCommandBuffer cb = A(VkCommandBuffer, 0);
    inside(cb);
    cb_state(cb)->query = cb_state(cb)->in_pass;
    vkCmdBeginQuery(cb, A(VkQueryPool, 1), A(uint32_t, 2), A(uint32_t, 3));
}
GUEST_VK("vkCmdEndQuery", g_vkCmdEndQuery) {
    VkCommandBuffer cb = A(VkCommandBuffer, 0);
    inside(cb);  // (ended in a pass, as it began)
    cb_state(cb)->query = false;
    vkCmdEndQuery(cb, A(VkQueryPool, 1), A(uint32_t, 2));
}
GUEST_VK("vkCmdResetQueryPool", g_vkCmdResetQueryPool) {
    VkCommandBuffer cb = A(VkCommandBuffer, 0);
    outside(cb);
    vkCmdResetQueryPool(cb, A(VkQueryPool, 1), A(uint32_t, 2), A(uint32_t, 3));
}

// ================================================================== copies and barriers
GUEST_VK("vkCmdCopyImage", g_vkCmdCopyImage) {
    VkCommandBuffer cb = A(VkCommandBuffer, 0);
    outside(cb);
    vkCmdCopyImage(cb, A(VkImage, 1), GENERAL, A(VkImage, 3), GENERAL, A(uint32_t, 5), A(const VkImageCopy *, 6));
}
GUEST_VK("vkCmdCopyImageToBuffer", g_vkCmdCopyImageToBuffer) {
    VkCommandBuffer cb = A(VkCommandBuffer, 0);
    if (A(uint32_t, 4) && (A(const VkBufferImageCopy *, 5)->imageSubresource.aspectMask & VK_IMAGE_ASPECT_DEPTH_BIT)) {
        static _Atomic int once;
        // (24-bit values for the game to read: with 32-bit float depth they'd need converting)
        if (!once++) LOG("[gvk] the game reads its depth buffer back%s\n",
                         vk_guest_format(VK_FORMAT_D24_UNORM_S8_UINT) == VK_FORMAT_D24_UNORM_S8_UINT ? "" : ": in the wrong format on this GPU");
    }
    outside(cb);
    vkCmdCopyImageToBuffer(cb, A(VkImage, 1), GENERAL, A(VkBuffer, 3), A(uint32_t, 4), A(const VkBufferImageCopy *, 5));
}

// (ten arguments: the last two on the stack, eight bytes each)
GUEST_VK("vkCmdPipelineBarrier", g_vkCmdPipelineBarrier) {
    const uint64_t *st = (const uint64_t *)(uintptr_t)c->sp;
    VkCommandBuffer cb = A(VkCommandBuffer, 0);
    uint32_t n = (uint32_t)st[0];
    const VkImageMemoryBarrier *im = (const VkImageMemoryBarrier *)(uintptr_t)st[1];
    VkImageMemoryBarrier b[32];
    outside(cb);
    VkPipelineStageFlags src = A(uint32_t, 1) | VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, dst = A(uint32_t, 2) | VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
    uint32_t done = 0;
    do {
        uint32_t k = n - done < 32 ? n - done : 32;
        for (uint32_t i = 0; i < k; i++) {
            b[i] = im[done + i];
            // (all images are in one layout: what's left of the barrier is its accesses. A staging image the game has
            // filled goes from PREINITIALIZED, which keeps what was written)
            b[i].oldLayout = b[i].oldLayout == VK_IMAGE_LAYOUT_PREINITIALIZED ? b[i].oldLayout : GENERAL;
            b[i].newLayout = GENERAL;
            b[i].srcQueueFamilyIndex = b[i].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        }
        vkCmdPipelineBarrier(cb, src, dst, A(uint32_t, 3), done ? 0 : A(uint32_t, 4), A(const VkMemoryBarrier *, 5), done ? 0 : A(uint32_t, 6),
                             A(const VkBufferMemoryBarrier *, 7), k, b);
        done += k;
    } while (done < n);
}

// Descriptors naming images: in GENERAL
GUEST_VK("vkUpdateDescriptorSets", g_vkUpdateDescriptorSets) {
    uint32_t n = A(uint32_t, 1), ni = 0;
    const VkWriteDescriptorSet *w = A(const VkWriteDescriptorSet *, 2);
    static __thread VkWriteDescriptorSet *wb;
    static __thread VkDescriptorImageInfo *ib;
    static __thread uint32_t wcap, icap;
#define HAS_IMAGES(t) ((t) == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER || (t) == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE || \
                       (t) == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE || (t) == VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT)
    for (uint32_t i = 0; i < n; i++)
        if (HAS_IMAGES(w[i].descriptorType)) ni += w[i].descriptorCount;
    if (n > wcap) wb = realloc(wb, (wcap = n + 64) * sizeof *wb);
    if (ni > icap) ib = realloc(ib, (icap = ni + 64) * sizeof *ib);
    if ((n && !wb) || (ni && !ib)) FATAL("out of memory\n");
    ni = 0;
    for (uint32_t i = 0; i < n; i++) {
        wb[i] = w[i];
        if (!HAS_IMAGES(w[i].descriptorType)) continue;
        for (uint32_t k = 0; k < w[i].descriptorCount; k++) {
            ib[ni + k] = w[i].pImageInfo[k];
            ib[ni + k].imageLayout = GENERAL;
        }
        wb[i].pImageInfo = ib + ni;
        ni += w[i].descriptorCount;
    }
    vkUpdateDescriptorSets(g_vk.dev, n, wb, A(uint32_t, 3), A(const VkCopyDescriptorSet *, 4));
}

// ================================================================== images into GENERAL before their first use
// Each image bound to its memory waits here for the next submission, which a command buffer of ours with their
// transitions goes ahead of. (Linear ones the game fills itself are moved by its own barriers.)
typedef struct { VkImage img; VkImageAspectFlags aspect; } NewImage;
static NewImage *fresh;
static uint32_t nfresh, fresh_cap;
static pthread_mutex_t fresh_lock = PTHREAD_MUTEX_INITIALIZER;

static VkImageAspectFlags aspect_of(VkFormat f) {
    switch (f) {
    case VK_FORMAT_D16_UNORM: case VK_FORMAT_X8_D24_UNORM_PACK32: case VK_FORMAT_D32_SFLOAT: return VK_IMAGE_ASPECT_DEPTH_BIT;
    case VK_FORMAT_D16_UNORM_S8_UINT: case VK_FORMAT_D24_UNORM_S8_UINT: case VK_FORMAT_D32_SFLOAT_S8_UINT:
        return VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
    case VK_FORMAT_S8_UINT: return VK_IMAGE_ASPECT_STENCIL_BIT;
    default: return VK_IMAGE_ASPECT_COLOR_BIT;
    }
}

// Images waiting for their memory, by handle (made and bound by any thread)
typedef struct { VkImage img; VkFormat format; } Made;
static Made *made;
static uint32_t nmade, made_cap;

void vk_guest_image_made(VkImage img, VkFormat format) {
    pthread_mutex_lock(&fresh_lock);
    if (nmade == made_cap) made = realloc(made, (made_cap = made_cap ? made_cap * 2 : 256) * sizeof *made);
    if (!made) FATAL("out of memory\n");
    made[nmade++] = (Made){img, format};
    pthread_mutex_unlock(&fresh_lock);
}
void vk_guest_image_bound(VkImage img) {
    pthread_mutex_lock(&fresh_lock);
    for (uint32_t i = nmade; i-- > 0;) {
        if (made[i].img != img) continue;
        if (nfresh == fresh_cap) fresh = realloc(fresh, (fresh_cap = fresh_cap ? fresh_cap * 2 : 256) * sizeof *fresh);
        if (!fresh) FATAL("out of memory\n");
        fresh[nfresh++] = (NewImage){img, aspect_of(made[i].format)};
        made[i] = made[--nmade];
        break;
    }
    pthread_mutex_unlock(&fresh_lock);
}
void vk_guest_image_gone(VkImage img) {
    pthread_mutex_lock(&fresh_lock);
    for (uint32_t i = nmade; i-- > 0;)
        if (made[i].img == img) { made[i] = made[--nmade]; break; }
    for (uint32_t i = nfresh; i-- > 0;)
        if (fresh[i].img == img) { fresh[i] = fresh[--nfresh]; break; }
    pthread_mutex_unlock(&fresh_lock);
}

#define RING 16
static struct { VkCommandBuffer cb; VkFence fence; bool busy; } ring[RING];
static VkCommandPool ring_pool;
static int ring_at;

// (the queue locked)
void vk_guest_images_ready(void) {
    pthread_mutex_lock(&fresh_lock);
    if (nfresh) {
        if (!ring_pool) {
            VkCommandPoolCreateInfo pi = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                                          .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, .queueFamilyIndex = g_vk.qfam};
            VK_CHECK(vkCreateCommandPool(g_vk.dev, &pi, NULL, &ring_pool));
        }
        ring_at = (ring_at + 1) % RING;
        VkCommandBuffer *cb = &ring[ring_at].cb;
        if (!*cb) {
            VkCommandBufferAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = ring_pool,
                                              .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
            VK_CHECK(vkAllocateCommandBuffers(g_vk.dev, &ai, cb));
            VkFenceCreateInfo fi = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
            VK_CHECK(vkCreateFence(g_vk.dev, &fi, NULL, &ring[ring_at].fence));
        }
        if (ring[ring_at].busy) {
            VK_CHECK(vkWaitForFences(g_vk.dev, 1, &ring[ring_at].fence, VK_TRUE, UINT64_MAX));
            vkResetFences(g_vk.dev, 1, &ring[ring_at].fence);
        }
        VkCommandBufferBeginInfo bi = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
        VK_CHECK(vkBeginCommandBuffer(*cb, &bi));
        VkImageMemoryBarrier b[64];
        for (uint32_t done = 0; done < nfresh;) {
            uint32_t k = nfresh - done < 64 ? nfresh - done : 64;
            for (uint32_t i = 0; i < k; i++)
                b[i] = (VkImageMemoryBarrier){.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT,
                                              .dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT,
                                              .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED, .newLayout = GENERAL,
                                              .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                                              .image = fresh[done + i].img,
                                              .subresourceRange = {fresh[done + i].aspect, 0, VK_REMAINING_MIP_LEVELS, 0, VK_REMAINING_ARRAY_LAYERS}};
            vkCmdPipelineBarrier(*cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, NULL, 0, NULL, k, b);
            done += k;
        }
        VK_CHECK(vkEndCommandBuffer(*cb));
        VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = cb};
        VK_CHECK(vkQueueSubmit(g_vk.queue, 1, &si, ring[ring_at].fence));
        ring[ring_at].busy = true;
        nfresh = 0;
    }
    pthread_mutex_unlock(&fresh_lock);
}
