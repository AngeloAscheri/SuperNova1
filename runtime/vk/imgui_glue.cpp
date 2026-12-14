// Dear ImGui's Vulkan backend on our device: it draws inside the window image's pass (device.c vk_frame_pass).
#include <string.h>

#include <utility>
#include <vector>

#include "imgui.h"
#include "imgui_impl_vulkan.h"

extern "C" {
#include "vk.h"
bool vk_imgui_init(void);
uint64_t vk_imgui_texture(const void *rgba, int w, int h);
void vk_imgui_texture_part(uint64_t id, const void *rgba, int x, int y, int w, int h);
}

bool vk_imgui_init(void) {
    if (ImGui::GetIO().BackendRendererUserData) return true;
    ImGui_ImplVulkan_InitInfo ii = {};
    ii.ApiVersion = g_vk.api;
    ii.Instance = g_vk.inst;
    ii.PhysicalDevice = g_vk.phys;
    ii.Device = g_vk.dev;
    ii.QueueFamily = g_vk.qfam;
    ii.Queue = g_vk.queue;
    ii.DescriptorPoolSize = 64;
    ii.MinImageCount = 2;
    ii.ImageCount = (g_vk.sc_count > 3 ? g_vk.sc_count : 3) + 1;  // (its vertex buffers rotate: the frames in flight)
    ii.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
    ii.PipelineCache = g_vk.pcache;
    ii.RenderPass = g_vk.pass;
    bool ok = ImGui_ImplVulkan_Init(&ii);
    if (ok) {  // (its font's picture, sent now: with the queue locked, which the game's thread uses too)
        vk_queue_lock();
        ImGui_ImplVulkan_CreateFontsTexture();
        vk_queue_unlock();
    } else LOG("[vk] ImGui's Vulkan backend didn't start\n");
    return ok;
}

static std::vector<std::pair<uint64_t, VkImage>> textures;  // (each with its image: what vk_imgui_texture_part writes into)

// A picture for ImGui: RGBA8, kept until the program ends. Its ImTextureID, 0 if it can't be made
uint64_t vk_imgui_texture(const void *rgba, int w, int h) {
    VkImageCreateInfo ci = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ci.imageType = VK_IMAGE_TYPE_2D;
    ci.format = VK_FORMAT_R8G8B8A8_UNORM;
    ci.extent = {(uint32_t)w, (uint32_t)h, 1};
    ci.mipLevels = 1, ci.arrayLayers = 1;
    ci.samples = VK_SAMPLE_COUNT_1_BIT;
    ci.tiling = VK_IMAGE_TILING_OPTIMAL;
    ci.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    VkImage img;
    if (vkCreateImage(g_vk.dev, &ci, NULL, &img) != VK_SUCCESS) return 0;
    VkMemoryRequirements mr;
    vkGetImageMemoryRequirements(g_vk.dev, img, &mr);
    VkMemoryAllocateInfo ai = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = mr.size;
    ai.memoryTypeIndex = vk_mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0);
    VkDeviceMemory mem;
    if (ai.memoryTypeIndex == UINT32_MAX || vkAllocateMemory(g_vk.dev, &ai, NULL, &mem) != VK_SUCCESS) {
        vkDestroyImage(g_vk.dev, img, NULL);
        return 0;
    }
    vkBindImageMemory(g_vk.dev, img, mem, 0);
    VkHostBuf up = vk_host_buffer((uint64_t)w * h * 4, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false);
    memcpy(up.ptr, rgba, (size_t)w * h * 4);
    VkCommandBuffer cb = vk_once_begin();
    vk_image_barrier(cb, img, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkBufferImageCopy rg = {};
    rg.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    rg.imageExtent = {(uint32_t)w, (uint32_t)h, 1};
    vkCmdCopyBufferToImage(cb, up.buf, img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &rg);
    vk_image_barrier(cb, img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    vk_once_end(cb);
    vk_host_buffer_free(&up);
    VkImageViewCreateInfo vi = {VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vi.image = img;
    vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vi.format = VK_FORMAT_R8G8B8A8_UNORM;
    vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VkImageView view;
    if (vkCreateImageView(g_vk.dev, &vi, NULL, &view) != VK_SUCCESS) return 0;
    const uint64_t id = (uint64_t)ImGui_ImplVulkan_AddTexture(vk_linear_sampler(), view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    textures.push_back({id, img});
    return id;
}
// Other pixels for a part of one
void vk_imgui_texture_part(uint64_t id, const void *rgba, int x, int y, int w, int h) {
    VkImage img = VK_NULL_HANDLE;
    for (auto &t : textures) if (t.first == id) img = t.second;
    if (!img) return;
    VkHostBuf up = vk_host_buffer((uint64_t)w * h * 4, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false);
    memcpy(up.ptr, rgba, (size_t)w * h * 4);
    VkCommandBuffer cb = vk_once_begin();
    vk_image_barrier(cb, img, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkBufferImageCopy rg = {};
    rg.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    rg.imageOffset = {x, y, 0};
    rg.imageExtent = {(uint32_t)w, (uint32_t)h, 1};
    vkCmdCopyBufferToImage(cb, up.buf, img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &rg);
    vk_image_barrier(cb, img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    vk_once_end(cb);
    vk_host_buffer_free(&up);
}
