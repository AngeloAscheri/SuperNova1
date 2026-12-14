// Shared by the two halves of the game's Vulkan: guest.c (instance to present) and guest_cmd.c (what it records).
#pragma once
#include "../hle.h"
#include "vk.h"

int vk_trace_level(void);  // LARECOMP_VK_TRACE

// The game takes the console's formats for granted. AMD's GPUs have no 24-bit depth (D24_UNORM_S8_UINT): 32-bit float
// there, for its images, their views and the passes drawing to them.
VkFormat vk_guest_format(VkFormat f);

// A host version of a Vulkan function the game calls (hle.h HLE_FUNC), traced at LARECOMP_VK_TRACE=2
#define GUEST_VK(sym, fn)                                                                                  \
    static void fn##_do(Cpu *c);                                                                           \
    HLE_FUNC(sym, fn) {                                                                                    \
        uint64_t a0 = c->x[0], a1 = c->x[1], a2 = c->x[2], a3 = c->x[3];                                   \
        fn##_do(c);                                                                                        \
        if (vk_trace_level() > 1) LOG("[gvk] " sym "(%llx, %llx, %llx, %llx) = %d\n", (unsigned long long)a0, \
                                      (unsigned long long)a1, (unsigned long long)a2, (unsigned long long)a3, (int)c->x[0]); \
    }                                                                                                      \
    static void fn##_do(Cpu *c)

// ---- guest_cmd.c
void vk_guest_image_made(VkImage img, VkFormat format);  // (an image that starts UNDEFINED)
void vk_guest_image_bound(VkImage img);
void vk_guest_image_gone(VkImage img);
void vk_guest_images_ready(void);  // before each submission, the queue locked: the new ones' first transition
void vk_guest_cmd_stats(uint64_t *passes, uint64_t *splits);

// ---- spirv.c
uint32_t *vk_spirv_fix(const uint32_t *words, size_t n, size_t *out_n);
