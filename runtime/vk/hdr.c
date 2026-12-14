// HDR: the window's picture put together in floating point, where 1 is the display's normal white, and turned into HDR10
// (Rec. 2020, PQ) at the end. The game draws for an ordinary display, so nothing in it is brighter than white; what's near
// white - stars, fire, the sun, glows - is raised above it as the game's picture is drawn (guest.c's fragment shader,
// vk_hdr_show), more the nearer it is. The menus stay at normal white.
#include <math.h>
#include <string.h>

#include "../hle.h"
#include "../settings.h"
#include "vk.h"

#define FORMAT VK_FORMAT_R16G16B16A16_SFLOAT
static VkImage img;
static VkDeviceMemory mem;
static VkImageView view;
static VkFramebuffer fb;
static VkRenderPass out_pass;
static VkPipeline pipe_;
static VkPipelineLayout layout;
static VkDescriptorSet set;
static VkFormat out_format;

VkFormat vk_hdr_format(void) { return FORMAT; }
VkFramebuffer vk_hdr_framebuffer(void) { return fb; }
VkRenderPass vk_hdr_out_pass(void) { return out_pass; }
void vk_hdr_show(float v[2]) {  // for the game's picture: how far its brightest goes over white, 0 nothing
    v[0] = g_vk.hdr ? (g_settings.hdr_peak / g_settings.hdr_white - 1) * g_settings.hdr_boost : 0;
    if (v[0] < 0) v[0] = 0;
    v[1] = 0.72f;  // (from this bright on)
}

static void make_out(void) {
    if (out_pass) return;
    VkAttachmentDescription a = {.format = out_format, .samples = VK_SAMPLE_COUNT_1_BIT, .loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                                 .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
                                 .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED, .finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkAttachmentReference ref = {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sp = {.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS, .colorAttachmentCount = 1, .pColorAttachments = &ref};
    VkSubpassDependency dep = {.srcSubpass = VK_SUBPASS_EXTERNAL, .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                               .dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT};
    VkRenderPassCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, .attachmentCount = 1, .pAttachments = &a, .subpassCount = 1, .pSubpasses = &sp,
                                 .dependencyCount = 1, .pDependencies = &dep};
    VK_CHECK(vkCreateRenderPass(g_vk.dev, &ci, NULL, &out_pass));
    VkSampler s = vk_linear_sampler();
    VkDescriptorSetLayout sl;
    VkDescriptorSetLayoutBinding b = {0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, &s};
    VkDescriptorSetLayoutCreateInfo li = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 1, .pBindings = &b};
    VK_CHECK(vkCreateDescriptorSetLayout(g_vk.dev, &li, NULL, &sl));
    VkPushConstantRange pr = {VK_SHADER_STAGE_FRAGMENT_BIT, 0, 8};
    VkPipelineLayoutCreateInfo pl = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &sl, .pushConstantRangeCount = 1, .pPushConstantRanges = &pr};
    VK_CHECK(vkCreatePipelineLayout(g_vk.dev, &pl, NULL, &layout));
    VkDescriptorPool pool;
    VkDescriptorPoolSize ps = {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1};
    VkDescriptorPoolCreateInfo di = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &ps};
    VK_CHECK(vkCreateDescriptorPool(g_vk.dev, &di, NULL, &pool));
    VkDescriptorSetAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = pool, .descriptorSetCount = 1, .pSetLayouts = &sl};
    VK_CHECK(vkAllocateDescriptorSets(g_vk.dev, &ai, &set));
    static const char vs[] =
        "#version 450\n"
        "void main() { vec2 uv = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2); gl_Position = vec4(uv * 2.0 - 1.0, 0.0, 1.0); }\n";
    static const char fs[] =
        "#version 450\nlayout(location = 0) out vec4 color;\nlayout(binding = 0) uniform sampler2D img;\n"
        "layout(push_constant) uniform P { float white, peak; };\n"
        "void main() {\n"
        "    vec3 c = pow(max(texelFetch(img, ivec2(gl_FragCoord.xy), 0).rgb, 0.0), vec3(2.2)) * white;\n"  // nits, Rec. 709
        "    float m = max(c.r, max(c.g, c.b));\n"
        "    if (m > peak) c *= peak / m;\n"  // (its color kept)
        "    c = mat3(0.6274, 0.0691, 0.0164, 0.3293, 0.9195, 0.0880, 0.0433, 0.0114, 0.8956) * c;\n"
        "    vec3 p = pow(c / 10000.0, vec3(0.1593017578125));\n"
        "    color = vec4(pow((0.8359375 + 18.8515625 * p) / (1.0 + 18.6875 * p), vec3(78.84375)), 1.0);\n"
        "}\n";
    VkShaderModule vm = vk_glsl(vs, false, "hdr.vert"), fm = vk_glsl(fs, true, "hdr.frag");
    VkPipelineShaderStageCreateInfo st[2] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = vm, .pName = "main"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = fm, .pName = "main"}};
    VkPipelineVertexInputStateCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia = {.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    VkPipelineViewportStateCreateInfo vp = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1};
    VkPipelineRasterizationStateCreateInfo rs = {.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .polygonMode = VK_POLYGON_MODE_FILL, .cullMode = VK_CULL_MODE_NONE, .lineWidth = 1};
    VkPipelineMultisampleStateCreateInfo ms = {.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};
    VkPipelineColorBlendAttachmentState ba = {.colorWriteMask = 0xF};
    VkPipelineColorBlendStateCreateInfo cb = {.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1, .pAttachments = &ba};
    VkDynamicState dy[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo ds = {.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = 2, .pDynamicStates = dy};
    VkGraphicsPipelineCreateInfo pi = {.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, .stageCount = 2, .pStages = st, .pVertexInputState = &vi,
                                       .pInputAssemblyState = &ia, .pViewportState = &vp, .pRasterizationState = &rs, .pMultisampleState = &ms, .pColorBlendState = &cb,
                                       .pDynamicState = &ds, .layout = layout, .renderPass = out_pass};
    VK_CHECK(vkCreateGraphicsPipelines(g_vk.dev, g_vk.pcache, 1, &pi, NULL, &pipe_));
    vkDestroyShaderModule(g_vk.dev, vm, NULL);
    vkDestroyShaderModule(g_vk.dev, fm, NULL);
}

void vk_hdr_window(VkFormat format, uint32_t w, uint32_t h) {  // the window's size changed (the device idle)
    out_format = format;
    make_out();
    if (img) vkDestroyFramebuffer(g_vk.dev, fb, NULL), vkDestroyImageView(g_vk.dev, view, NULL), vkDestroyImage(g_vk.dev, img, NULL), vkFreeMemory(g_vk.dev, mem, NULL);
    VkImageCreateInfo ii = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = FORMAT, .extent = {w, h, 1}, .mipLevels = 1, .arrayLayers = 1,
                            .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL, .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT};
    VK_CHECK(vkCreateImage(g_vk.dev, &ii, NULL, &img));
    VkMemoryRequirements mr;
    vkGetImageMemoryRequirements(g_vk.dev, img, &mr);
    VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size, .memoryTypeIndex = vk_mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0)};
    VK_CHECK(vkAllocateMemory(g_vk.dev, &ai, NULL, &mem));
    VK_CHECK(vkBindImageMemory(g_vk.dev, img, mem, 0));
    VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = img, .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = FORMAT,
                                .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    VK_CHECK(vkCreateImageView(g_vk.dev, &vi, NULL, &view));
    VkFramebufferCreateInfo fi = {.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, .renderPass = g_vk.pass, .attachmentCount = 1, .pAttachments = &view, .width = w, .height = h, .layers = 1};
    VK_CHECK(vkCreateFramebuffer(g_vk.dev, &fi, NULL, &fb));
    VkDescriptorImageInfo di = {.imageView = view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet wr = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &di};
    vkUpdateDescriptorSets(g_vk.dev, 1, &wr, 0, NULL);
}
void vk_hdr_metadata(void) {  // what the display is told to expect
    static PFN_vkSetHdrMetadataEXT fn;
    static bool looked;
    if (!looked) looked = true, fn = (PFN_vkSetHdrMetadataEXT)vkGetDeviceProcAddr(g_vk.dev, "vkSetHdrMetadataEXT");
    if (!fn || !g_vk.swapchain) return;
    VkHdrMetadataEXT m = {.sType = VK_STRUCTURE_TYPE_HDR_METADATA_EXT, .displayPrimaryRed = {0.708f, 0.292f}, .displayPrimaryGreen = {0.170f, 0.797f},
                          .displayPrimaryBlue = {0.131f, 0.046f}, .whitePoint = {0.3127f, 0.3290f}, .maxLuminance = g_settings.hdr_peak, .minLuminance = 0.001f,
                          .maxContentLightLevel = g_settings.hdr_peak, .maxFrameAverageLightLevel = g_settings.hdr_white};
    fn(g_vk.dev, 1, &g_vk.swapchain, &m);
}
void vk_hdr_finish(VkCommandBuffer cb, VkFramebuffer to) {  // the finished picture into the window's image
    static float told[2];
    if (told[0] != g_settings.hdr_peak || told[1] != g_settings.hdr_white) told[0] = g_settings.hdr_peak, told[1] = g_settings.hdr_white, vk_hdr_metadata();
    vk_image_barrier(cb, img, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    VkRect2D all = {{0, 0}, g_vk.sc_extent};
    VkRenderPassBeginInfo bi = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, .renderPass = out_pass, .framebuffer = to, .renderArea = all};
    vkCmdBeginRenderPass(cb, &bi, VK_SUBPASS_CONTENTS_INLINE);
    VkViewport vp = {0, 0, (float)all.extent.width, (float)all.extent.height, 0, 1};
    vkCmdSetViewport(cb, 0, 1, &vp);
    vkCmdSetScissor(cb, 0, 1, &all);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_);
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &set, 0, NULL);
    const float p[2] = {g_settings.hdr_white, g_settings.hdr_peak};
    vkCmdPushConstants(cb, layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof p, p);
    vkCmdDraw(cb, 3, 1, 0, 0);
    vkCmdEndRenderPass(cb);
}
// A screenshot's pixels (10 bits a channel, PQ) as an ordinary picture's; the brightest one's nits into the log
static float nits(uint32_t v) {
    const float p = powf((float)v / 1023, 1 / 78.84375f);
    return 10000 * powf(fmaxf(p - 0.8359375f, 0) / (18.8515625f - 18.6875f * p), 1 / 0.1593017578125f);
}
void vk_hdr_to_png(uint8_t *px, uint64_t n) {
    const bool rgb = out_format == VK_FORMAT_A2B10G10R10_UNORM_PACK32;  // (red in the low bits)
    float most = 0;
    for (uint64_t i = 0; i < n; i++) {
        uint32_t v;
        memcpy(&v, px + i * 4, 4);
        const float r = nits(rgb ? v & 1023 : v >> 20 & 1023), g = nits(v >> 10 & 1023), b = nits(rgb ? v >> 20 & 1023 : v & 1023);
        const float c[3] = {1.6605f * r - 0.5876f * g - 0.0728f * b, -0.1246f * r + 1.1329f * g - 0.0083f * b, -0.0182f * r - 0.1006f * g + 1.1187f * b};
        for (int k = 0; k < 3; k++) {
            most = fmaxf(most, c[k]);
            px[i * 4 + k] = (uint8_t)lroundf(fminf(1, powf(fmaxf(c[k], 0) / g_settings.hdr_white, 1 / 2.2f)) * 255);
        }
        px[i * 4 + 3] = 255;
    }
    LOG("[hdr] screenshot: at most %.0f nits (white is %.0f, the display's peak %.0f)\n", most, g_settings.hdr_white, g_settings.hdr_peak);
}
