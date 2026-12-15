// Dolphin texture packs: what most texture mods for these games are, made for the Wii games in Dolphin (GameBanana's) -
// PNGs named for the texture they replace, tex1_<w>x<h>[_m]_<hash>_<format>.png, the hash Dolphin's: XXH64 of the
// texture's data as the Wii has it (its first level). The Switch releases kept the Wii's texture data, byte for byte, in
// their own archives; their GPU library decodes a texture to RGBA8 on the CPU and copies it to the GPU, where the port
// sees it (guest_cmd.c, as prompts.c does). Each such copy of a size a pack has is encoded back into the GX formats the
// pack has for that size and hashed as Dolphin does; on a match the pack's PNG - at its own size, its smaller levels made
// from it - is what the texture's views show wherever the game binds them (vk_texpack_view, through vk_scale_view: the
// game's descriptor writes and those of the frames in between).
//
// A pack's picture is loaded the first time its texture comes by, on a thread of its own: the original shows until then,
// a moment. With "Load texture packs at start" (g_settings.texpack_prefetch) they're all loaded as the game starts. PNGs
// and DDS files (BC1 to BC7, compressed as they are, or RGBA8), as Dolphin takes them.
//
// Not matched: palette textures (C4, C8, C14X2: the copy has no palette), CMPR ones (the copy's colors don't give back
// the Wii's compressed blocks), and textures the games replace with their own HD versions (the copy is those).
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <dirent.h>
#include <sys/stat.h>

#include "../mods.h"
#include "../platform.h"
#include "../rt.h"
#include "../settings.h"
#include "../unpack.h"
#include "guest.h"
#include "renderer.h"
#include "tape.h"
#include "vk.h"

// ------------------------------------------------------------------ XXH64 (seed 0), as Dolphin hashes
#define P1 0x9E3779B185EBCA87ull
#define P2 0xC2B2AE3D27D4EB4Full
#define P3 0x165667B19E3779F9ull
#define P4 0x85EBCA77C2B2AE63ull
#define P5 0x27D4EB2F165667C5ull
static uint64_t rotl(uint64_t x, int r) { return x << r | x >> (64 - r); }
static uint64_t rd64(const uint8_t *p) { uint64_t v; memcpy(&v, p, 8); return v; }
static uint32_t rd32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t round1(uint64_t acc, uint64_t in) { return rotl(acc + in * P2, 31) * P1; }
static uint64_t merge(uint64_t h, uint64_t v) { return (h ^ round1(0, v)) * P1 + P4; }
static uint64_t xxh64(const uint8_t *b, size_t n) {
    size_t i = 0;
    uint64_t h;
    if (n >= 32) {
        uint64_t v1 = P1 + P2, v2 = P2, v3 = 0, v4 = 0 - P1;
        for (; i + 32 <= n; i += 32) v1 = round1(v1, rd64(b + i)), v2 = round1(v2, rd64(b + i + 8)), v3 = round1(v3, rd64(b + i + 16)), v4 = round1(v4, rd64(b + i + 24));
        h = rotl(v1, 1) + rotl(v2, 7) + rotl(v3, 12) + rotl(v4, 18);
        h = merge(merge(merge(merge(h, v1), v2), v3), v4);
    } else h = P5;
    h += n;
    for (; i + 8 <= n; i += 8) h = rotl(h ^ round1(0, rd64(b + i)), 27) * P1 + P4;
    if (i + 4 <= n) h = rotl(h ^ (uint64_t)rd32(b + i) * P1, 23) * P2 + P3, i += 4;
    for (; i < n; i++) h = rotl(h ^ b[i] * P5, 11) * P1;
    h ^= h >> 33, h *= P2, h ^= h >> 29, h *= P3, h ^= h >> 32;
    return h;
}

// ------------------------------------------------------------------ RGBA8 back into the Wii's GX formats
// (as the library decodes them: intensity in R, G and B, alpha in A; the narrower channels widened, so the top bits are
// the originals)
static const struct { uint8_t bits, bw, bh; } k_fmt[7] = {{4, 8, 8}, {8, 8, 4}, {8, 8, 4}, {16, 4, 4}, {16, 4, 4}, {16, 4, 4}, {32, 4, 4}};
static size_t gx_size(int f, uint32_t w, uint32_t h) {
    return (size_t)((w + k_fmt[f].bw - 1) / k_fmt[f].bw * k_fmt[f].bw) * ((h + k_fmt[f].bh - 1) / k_fmt[f].bh * k_fmt[f].bh) * k_fmt[f].bits / 8;
}
static void gx_encode(int f, const uint8_t *px, uint32_t w, uint32_t h, uint8_t *out) {
    const uint32_t bw = k_fmt[f].bw, bh = k_fmt[f].bh;
    size_t o = 0;
    for (uint32_t ty = 0; ty < h; ty += bh)
        for (uint32_t tx = 0; tx < w; tx += bw) {
            if (f == 6) {  // RGBA8: the tile's A and R pairs, then its G and B pairs
                for (uint32_t i = 0; i < 16; i++) {
                    const uint32_t x = tx + i % 4, y = ty + i / 4;
                    const uint8_t *p = x < w && y < h ? px + ((size_t)y * w + x) * 4 : (const uint8_t *)"\0\0\0\0";
                    out[o + 2 * i] = p[3], out[o + 2 * i + 1] = p[0], out[o + 32 + 2 * i] = p[1], out[o + 33 + 2 * i] = p[2];
                }
                o += 64;
                continue;
            }
            for (uint32_t i = 0; i < bw * bh; i++) {
                const uint32_t x = tx + i % bw, y = ty + i / bw;
                const uint8_t *p = x < w && y < h ? px + ((size_t)y * w + x) * 4 : (const uint8_t *)"\0\0\0\0";
                const unsigned r = p[0], g = p[1], b = p[2], a = p[3];
                unsigned v;
                switch (f) {
                case 0: if (i & 1) out[o + i / 2] |= (uint8_t)(r >> 4); else out[o + i / 2] = (uint8_t)(r >> 4 << 4); break;
                case 1: out[o + i] = (uint8_t)r; break;
                case 2: out[o + i] = (uint8_t)((a >> 4) << 4 | r >> 4); break;
                case 3: out[o + 2 * i] = (uint8_t)a, out[o + 2 * i + 1] = (uint8_t)r; break;
                case 4: v = (r >> 3) << 11 | (g >> 2) << 5 | b >> 3; out[o + 2 * i] = (uint8_t)(v >> 8), out[o + 2 * i + 1] = (uint8_t)v; break;
                default:  // RGB5A3: opaque 1RRRRRGGGGGBBBBB, else 0AAARRRRGGGGBBBB
                    v = a == 255 ? 0x8000 | (r >> 3) << 10 | (g >> 3) << 5 | b >> 3 : (a >> 5) << 12 | (r >> 4) << 8 | (g >> 4) << 4 | b >> 4;
                    out[o + 2 * i] = (uint8_t)(v >> 8), out[o + 2 * i + 1] = (uint8_t)v;
                }
            }
            o += (size_t)bw * bh * k_fmt[f].bits / 8;
        }
}

// ------------------------------------------------------------------ the packs
typedef struct {
    uint32_t w, h;  // the texture's (the PNG's own can be any)
    uint64_t hash;
    int fmt;
    char path[1200];
    // the picture on the GPU, once a texture matched
    VkImage img;
    VkDeviceMemory mem;
    VkImageView view;
    VkFormat format;  // (the picture's: RGBA8 for a PNG, a DDS's own)
    VkComponentMapping comp;
    _Atomic int state;  // S_*
    bool logged;
} Entry;
enum { S_NONE, S_ASKED, S_READY, S_FAILED };
static Entry *g_e;
static int g_n;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static void scan(const char *dir, int depth) {
    DIR *d = depth < 10 ? opendir(dir) : NULL;
    for (struct dirent *e; d && (e = readdir(d));) {
        if (e->d_name[0] == '.') continue;
        char p[1200];
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        unsigned w, h, f;
        char hex[17], rest[64];
        int used = 0;
        if (strncmp(e->d_name, "tex1_", 5)) {
            struct stat sb;
            if (!stat(p, &sb) && S_ISDIR(sb.st_mode)) scan(p, depth + 1);
            continue;
        }
        // tex1_<w>x<h>[_m]_<hash>[_<palette hash>]_<format>[_mip<n>].png
        const char *s = e->d_name + 5;
        if (sscanf(s, "%ux%u%n", &w, &h, &used) != 2) continue;
        s += used;
        if (!strncmp(s, "_m_", 3)) s += 2;
        if (sscanf(s, "_%16[0-9a-f]_%u%63s", hex, &f, rest) < 2 || strlen(hex) != 16 || f > 6) continue;  // (palette textures: a second hash, then a format above 6)
        if (strcmp(rest, ".png") && strcmp(rest, ".dds")) continue;  // (_mip<n>: the smaller levels are made, or the DDS has them)
        bool dup = false;  // (a higher mod's already)
        const uint64_t hash = strtoull(hex, NULL, 16);
        for (int i = 0; i < g_n && !dup; i++) dup = g_e[i].hash == hash && g_e[i].w == w && g_e[i].h == h && g_e[i].fmt == (int)f;
        if (dup) continue;
        Entry *m = realloc(g_e, sizeof *g_e * (size_t)(g_n + 1));
        if (!m) break;
        g_e = m;
        memset(&g_e[g_n], 0, sizeof *g_e);
        g_e[g_n].w = w, g_e[g_n].h = h, g_e[g_n].hash = hash, g_e[g_n].fmt = (int)f;
        snprintf(g_e[g_n].path, sizeof g_e[g_n].path, "%s", p);
        g_n++;
    }
    if (d) closedir(d);
}
static void ask(int i);
void vk_texpack_init(void) {  // (once the mods are known: the game's boot)
    static bool done;
    if (done) return;
    done = true;
    char roots[16][1100];
    const int n = mods_texture_roots(roots, 16);
    for (int i = 0; i < n; i++) {
        const int was = g_n;
        scan(roots[i], 0);
        LOG("[texpack] %s: %d textures for Dolphin (of formats this can match: I4, I8, IA4, IA8, RGB565, RGB5A3, RGBA8)\n", roots[i], g_n - was);
    }
    if (g_n && g_settings.texpack_prefetch) {  // (all of them now: no texture shows the original first)
        LOG("[texpack] loading all %d at the start (Load texture packs at start)\n", g_n);
        for (int i = 0; i < g_n; i++) ask(i);
    }
}

// ------------------------------------------------------------------ which guest texture shows which
static struct { GuestImage *img; int e; } g_map[4096];
static int map_find(GuestImage *g) {  // (locked) its slot, or the empty one it would take (-1: full)
    size_t k = ((uintptr_t)g >> 4) * 0x9E3779B97F4A7C15ull >> 52;
    for (int t = 0; t < 4096; t++, k = (k + 1) & 4095)
        if (g_map[k].img == g || !g_map[k].img) return (int)k;
    return -1;
}
static void map_drop(GuestImage *g) {  // (locked) out, and the ones after it moved up (open addressing)
    int k = map_find(g);
    if (k < 0 || g_map[k].img != g) return;
    g_map[k].img = NULL;
    for (int j = (k + 1) & 4095; g_map[j].img; j = (j + 1) & 4095) {
        GuestImage *m = g_map[j].img;
        const int e = g_map[j].e;
        g_map[j].img = NULL;
        const int to = map_find(m);
        g_map[to].img = m, g_map[to].e = e;
    }
}

// A DDS: its levels as they are (BC1 to BC7, or RGBA8 / BGRA8), when the GPU takes them
static uint8_t *dds_load(const char *path, VkFormat *fmt, uint32_t *w, uint32_t *h, uint32_t *levels, size_t *total, char *why, size_t cap) {
    FILE *f = fopen(path, "rb");
    if (!f) return snprintf(why, cap, "can't be read"), NULL;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *d = n > 148 && n < (1l << 30) ? malloc((size_t)n) : NULL;
    if (!d || fread(d, 1, (size_t)n, f) != (size_t)n) { fclose(f), free(d); return snprintf(why, cap, "can't be read"), NULL; }
    fclose(f);
    if (memcmp(d, "DDS ", 4)) { free(d); return snprintf(why, cap, "not a DDS"), NULL; }
    *h = rd32(d + 12), *w = rd32(d + 16), *levels = rd32(d + 28) ? rd32(d + 28) : 1;
    const uint32_t pf_flags = rd32(d + 80), cc = rd32(d + 84), bits = rd32(d + 88), rmask = rd32(d + 92);
    size_t at = 128;
    int block = 0;  // (bytes a 4x4 block; 0: 4 bytes a pixel)
    *fmt = VK_FORMAT_UNDEFINED;
    if (!memcmp(d + 84, "DXT1", 4)) *fmt = VK_FORMAT_BC1_RGBA_UNORM_BLOCK, block = 8;
    else if (!memcmp(d + 84, "DXT3", 4)) *fmt = VK_FORMAT_BC2_UNORM_BLOCK, block = 16;
    else if (!memcmp(d + 84, "DXT5", 4)) *fmt = VK_FORMAT_BC3_UNORM_BLOCK, block = 16;
    else if (!memcmp(d + 84, "ATI2", 4) || !memcmp(d + 84, "BC5U", 4)) *fmt = VK_FORMAT_BC5_UNORM_BLOCK, block = 16;
    else if (!memcmp(d + 84, "DX10", 4)) {
        at = 148;
        switch (rd32(d + 128)) {
        case 71: *fmt = VK_FORMAT_BC1_RGBA_UNORM_BLOCK, block = 8; break;
        case 72: *fmt = VK_FORMAT_BC1_RGBA_SRGB_BLOCK, block = 8; break;
        case 74: *fmt = VK_FORMAT_BC2_UNORM_BLOCK, block = 16; break;
        case 77: *fmt = VK_FORMAT_BC3_UNORM_BLOCK, block = 16; break;
        case 78: *fmt = VK_FORMAT_BC3_SRGB_BLOCK, block = 16; break;
        case 80: *fmt = VK_FORMAT_BC4_UNORM_BLOCK, block = 8; break;
        case 83: *fmt = VK_FORMAT_BC5_UNORM_BLOCK, block = 16; break;
        case 95: *fmt = VK_FORMAT_BC6H_UFLOAT_BLOCK, block = 16; break;
        case 98: *fmt = VK_FORMAT_BC7_UNORM_BLOCK, block = 16; break;
        case 99: *fmt = VK_FORMAT_BC7_SRGB_BLOCK, block = 16; break;
        case 28: *fmt = VK_FORMAT_R8G8B8A8_UNORM; break;
        case 87: *fmt = VK_FORMAT_B8G8R8A8_UNORM; break;
        default: break;
        }
    } else if ((pf_flags & 0x40) && bits == 32) *fmt = rmask == 0xFF ? VK_FORMAT_R8G8B8A8_UNORM : VK_FORMAT_B8G8R8A8_UNORM;
    (void)cc;
    if (*fmt == VK_FORMAT_UNDEFINED) { free(d); return snprintf(why, cap, "a DDS of a kind this doesn't read"), NULL; }
    if (block && !g_vk.features.textureCompressionBC) { free(d); return snprintf(why, cap, "compressed (BC), which this GPU doesn't take"), NULL; }
    *total = 0;
    for (uint32_t l = 0; l < *levels; l++) {
        const uint32_t lw = *w >> l ? *w >> l : 1, lh = *h >> l ? *h >> l : 1;
        const size_t sz = block ? (size_t)((lw + 3) / 4) * ((lh + 3) / 4) * (size_t)block : (size_t)lw * lh * 4;
        if (at + *total + sz > (size_t)n) { *levels = l; break; }
        *total += sz;
    }
    if (!*levels) { free(d); return snprintf(why, cap, "cut short"), NULL; }
    uint8_t *out = malloc(*total);
    if (out) memcpy(out, d + at, *total);
    free(d);
    return out;
}
static size_t level_size(VkFormat f, uint32_t w, uint32_t h) {
    const int block = f == VK_FORMAT_BC1_RGBA_UNORM_BLOCK || f == VK_FORMAT_BC1_RGBA_SRGB_BLOCK || f == VK_FORMAT_BC4_UNORM_BLOCK ? 8
                      : f >= VK_FORMAT_BC1_RGB_UNORM_BLOCK && f <= VK_FORMAT_BC7_SRGB_BLOCK ? 16 : 0;
    return block ? (size_t)((w + 3) / 4) * ((h + 3) / 4) * (size_t)block : (size_t)w * h * 4;
}

// The pack's picture on the GPU: a PNG as RGBA8, every smaller level made from it (a box filter); a DDS as it is. In
// GENERAL as the game's images are
static bool make_image(Entry *e) {
    char why[200] = "";
    uint32_t w, h, levels = 1;
    VkFormat vf = VK_FORMAT_R8G8B8A8_UNORM;
    size_t total = 0;
    uint8_t *all = NULL;
    const uint64_t t0 = plat_now_ns();
    const size_t pl = strlen(e->path);
    if (pl > 4 && !strcmp(e->path + pl - 4, ".dds")) {
        all = dds_load(e->path, &vf, &w, &h, &levels, &total, why, sizeof why);
        if (!all) { LOG("[texpack] %s: %s\n", e->path, why); return false; }
        goto upload;
    }
    {
        uint8_t *px = png_load(e->path, &w, &h, why, sizeof why);
        if (!px) { LOG("[texpack] %s: %s\n", e->path, why); return false; }
        while ((w >> levels) || (h >> levels)) levels++;
        total = 0;
        for (uint32_t l = 0; l < levels; l++) total += (size_t)(w >> l ? w >> l : 1) * (h >> l ? h >> l : 1) * 4;
        all = malloc(total);
        if (!all) { free(px); return false; }
        memcpy(all, px, (size_t)w * h * 4);
        free(px);
        size_t mat = 0;
        for (uint32_t l = 1; l < levels; l++) {
            const uint32_t pw = w >> (l - 1) ? w >> (l - 1) : 1, ph = h >> (l - 1) ? h >> (l - 1) : 1, nw = w >> l ? w >> l : 1, nh = h >> l ? h >> l : 1;
            const uint8_t *s = all + mat;
            uint8_t *d = all + mat + (size_t)pw * ph * 4;
            for (uint32_t y = 0; y < nh; y++)
                for (uint32_t x = 0; x < nw; x++)
                    for (int c = 0; c < 4; c++) {
                        const uint32_t x0 = x * 2 < pw ? x * 2 : pw - 1, x1 = x * 2 + 1 < pw ? x * 2 + 1 : pw - 1, y0 = y * 2 < ph ? y * 2 : ph - 1, y1 = y * 2 + 1 < ph ? y * 2 + 1 : ph - 1;
                        d[((size_t)y * nw + x) * 4 + c] = (uint8_t)((s[((size_t)y0 * pw + x0) * 4 + c] + s[((size_t)y0 * pw + x1) * 4 + c] + s[((size_t)y1 * pw + x0) * 4 + c] +
                                                                     s[((size_t)y1 * pw + x1) * 4 + c] + 2) / 4);
                    }
            mat += (size_t)pw * ph * 4;
        }
    }
upload:;
    if (levels > 16) levels = 16;
    e->format = vf;
    VkImageCreateInfo ii = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = vf, .extent = {w, h, 1},
                            .mipLevels = levels, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL,
                            .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
    VK_CHECK(vkCreateImage(g_vk.dev, &ii, NULL, &e->img));
    VkMemoryRequirements mr;
    vkGetImageMemoryRequirements(g_vk.dev, e->img, &mr);
    VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size,
                               .memoryTypeIndex = vk_mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0)};
    VK_CHECK(vkAllocateMemory(g_vk.dev, &ai, NULL, &e->mem));
    VK_CHECK(vkBindImageMemory(g_vk.dev, e->img, e->mem, 0));
    // the pixels through a buffer, on a command buffer of its own, waited for (once per picture)
    VkBuffer buf;
    VkDeviceMemory bmem;
    VkBufferCreateInfo bi = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = total, .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT};
    VK_CHECK(vkCreateBuffer(g_vk.dev, &bi, NULL, &buf));
    vkGetBufferMemoryRequirements(g_vk.dev, buf, &mr);
    ai.allocationSize = mr.size;
    ai.memoryTypeIndex = vk_mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, 0);
    VK_CHECK(vkAllocateMemory(g_vk.dev, &ai, NULL, &bmem));
    VK_CHECK(vkBindBufferMemory(g_vk.dev, buf, bmem, 0));
    void *map;
    VK_CHECK(vkMapMemory(g_vk.dev, bmem, 0, VK_WHOLE_SIZE, 0, &map));
    memcpy(map, all, total);
    vkUnmapMemory(g_vk.dev, bmem);
    free(all);
    static VkCommandPool pool;
    if (!pool) {
        VkCommandPoolCreateInfo pi = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT, .queueFamilyIndex = g_vk.qfam};
        VK_CHECK(vkCreateCommandPool(g_vk.dev, &pi, NULL, &pool));
    }
    VkCommandBuffer cb;
    VkCommandBufferAllocateInfo ci = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = pool, .commandBufferCount = 1};
    VK_CHECK(vkAllocateCommandBuffers(g_vk.dev, &ci, &cb));
    VkCommandBufferBeginInfo cbi = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    VK_CHECK(vkBeginCommandBuffer(cb, &cbi));
    VkImageMemoryBarrier b = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                              .newLayout = VK_IMAGE_LAYOUT_GENERAL, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                              .image = e->img, .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, levels, 0, 1}};
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &b);
    VkBufferImageCopy r[16];
    size_t at = 0;
    for (uint32_t l = 0; l < levels; l++) {
        const uint32_t lw = w >> l ? w >> l : 1, lh = h >> l ? h >> l : 1;
        r[l] = (VkBufferImageCopy){.bufferOffset = at, .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, l, 0, 1}, .imageExtent = {lw, lh, 1}};
        at += level_size(vf, lw, lh);
    }
    vkCmdCopyBufferToImage(cb, buf, e->img, VK_IMAGE_LAYOUT_GENERAL, levels, r);
    b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT, b.oldLayout = b.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, NULL, 0, NULL, 1, &b);
    VK_CHECK(vkEndCommandBuffer(cb));
    VkFence fence;
    VkFenceCreateInfo fi = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VK_CHECK(vkCreateFence(g_vk.dev, &fi, NULL, &fence));
    VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb};
    vk_queue_lock();
    VK_CHECK(vkQueueSubmit(g_vk.queue, 1, &si, fence));
    vk_queue_unlock();
    VK_CHECK(vkWaitForFences(g_vk.dev, 1, &fence, VK_TRUE, UINT64_MAX));
    vkDestroyFence(g_vk.dev, fence, NULL);
    vkFreeCommandBuffers(g_vk.dev, pool, 1, &cb);
    vkDestroyBuffer(g_vk.dev, buf, NULL);
    vkFreeMemory(g_vk.dev, bmem, NULL);
    LOG("[texpack] %s: %ux%u, %u levels (Vulkan format %d), ready in %.1f ms\n", e->path, w, h, levels, vf, (double)(plat_now_ns() - t0) / 1e6);
    return true;
}

// ------------------------------------------------------------------ loading, on a thread of its own
static pthread_mutex_t q_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t q_cond = PTHREAD_COND_INITIALIZER;
static int *g_q, g_qn, g_qcap;
static void *loader(void *arg) {
    (void)arg;
    for (;;) {
        pthread_mutex_lock(&q_lock);
        while (!g_qn) pthread_cond_wait(&q_cond, &q_lock);
        const int i = g_q[0];
        memmove(g_q, g_q + 1, (size_t)--g_qn * sizeof *g_q);
        pthread_mutex_unlock(&q_lock);
        const bool ok = make_image(&g_e[i]);
        atomic_store(&g_e[i].state, ok ? S_READY : S_FAILED);
    }
    return NULL;
}
static void ask(int i) {  // (once each)
    int was = S_NONE;
    if (!atomic_compare_exchange_strong(&g_e[i].state, &was, S_ASKED)) return;
    static bool started;
    pthread_mutex_lock(&q_lock);
    if (!started) {
        pthread_t t;
        started = pthread_create(&t, NULL, loader, NULL) == 0;
        if (started) pthread_detach(t);
    }
    if (g_qn == g_qcap) {
        int *m = realloc(g_q, sizeof *g_q * (size_t)(g_qcap = g_qcap ? g_qcap * 2 : 64));
        if (!m) FATAL("out of memory\n");
        g_q = m;
    }
    g_q[g_qn++] = i;
    pthread_cond_signal(&q_cond);
    pthread_mutex_unlock(&q_lock);
}

// As the game copies a decoded texture to the GPU: is it one a pack has?
void vk_texpack_upload(GuestImage *from, GuestImage *to, const VkImageCopy *r) {
    static bool started;
    if (!started) started = true, vk_texpack_init();  // (the mods are known by the first texture: services/fs.c)
    if (!g_n) return;
    const uint32_t w = r->extent.width, h = r->extent.height;
    pthread_mutex_lock(&lock);
    map_drop(to);  // (whatever it showed, it's this now)
    pthread_mutex_unlock(&lock);
    if (r->dstSubresource.mipLevel || r->srcOffset.x || r->srcOffset.y || r->dstOffset.x || r->dstOffset.y || to->w != w || to->h != h ||
        from->format != VK_FORMAT_R8G8B8A8_UNORM)
        return;
    unsigned fmts = 0;
    for (int i = 0; i < g_n; i++) if (g_e[i].w == w && g_e[i].h == h) fmts |= 1u << g_e[i].fmt;
    if (!fmts) return;
    GuestMem *m = from->mem ? vk_guest_get((uint64_t)from->mem) : NULL;
    if (!m || !m->ptr || from->at < m->at) return;
    VkSubresourceLayout l;
    vkGetImageSubresourceLayout(g_vk.dev, from->img, &(VkImageSubresource){VK_IMAGE_ASPECT_COLOR_BIT, 0, 0}, &l);
    const uint8_t *src = m->ptr + (from->at - m->at) + l.offset;
    uint8_t *px = malloc((size_t)w * h * 4), *gx = malloc((size_t)w * h * 4 + 64);
    if (!px || !gx) { free(px), free(gx); return; }
    for (uint32_t y = 0; y < h; y++) memcpy(px + (size_t)y * w * 4, src + (uint64_t)y * l.rowPitch, (size_t)w * 4);
    int hit = -1;
    for (int f = 0; f < 7 && hit < 0; f++) {
        if (!(fmts >> f & 1)) continue;
        const size_t n = gx_size(f, w, h);
        memset(gx, 0, n);
        gx_encode(f, px, w, h, gx);
        const uint64_t hash = xxh64(gx, n);
        static int see = -1;  // (test) LARECOMP_TEXPACK_SEE=1: the hashes of the copies a pack's sizes have, in the log
        if (see < 0) see = getenv("LARECOMP_TEXPACK_SEE") != NULL;
        if (see) LOG("[texpack] a %ux%u copy as format %d: %016llx (pixel 0: %02x %02x %02x %02x)\n", w, h, f, (unsigned long long)hash, px[0], px[1], px[2], px[3]);
        for (int i = 0; i < g_n && hit < 0; i++) if (g_e[i].hash == hash && g_e[i].fmt == f && g_e[i].w == w && g_e[i].h == h) hit = i;
    }
    free(px), free(gx);
    if (hit < 0) return;
    Entry *e = &g_e[hit];
    ask(hit);
    pthread_mutex_lock(&lock);
    const int k = map_find(to);
    if (k >= 0) g_map[k].img = to, g_map[k].e = hit;
    if (!e->logged) e->logged = true, LOG("[texpack] a %ux%u texture of the game's is %s's\n", w, h, e->path);
    pthread_mutex_unlock(&lock);
}

// The view the game binds, or the pack's picture in its place (VK_NULL_HANDLE: as it is)
VkImageView vk_texpack_view(VkImageView view) {
    if (!g_n) return VK_NULL_HANDLE;
    GuestView *v = vk_guest_get((uint64_t)view);
    if (!v || !v->img) return VK_NULL_HANDLE;
    VkImageView out = VK_NULL_HANDLE;
    pthread_mutex_lock(&lock);
    const int k = map_find(v->img);
    if (k >= 0 && g_map[k].img == v->img) {
        Entry *e = &g_e[g_map[k].e];
        if (atomic_load(&e->state) != S_READY) e = NULL;
        else if (!e->view) {
            e->comp = v->ci.components;
            VkImageViewCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = e->img, .viewType = VK_IMAGE_VIEW_TYPE_2D,
                                        .format = e->format, .components = v->ci.components,
                                        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, VK_REMAINING_MIP_LEVELS, 0, 1}};
            VK_CHECK(vkCreateImageView(g_vk.dev, &ci, NULL, &e->view));
        }
        if (e && v->ci.viewType == VK_IMAGE_VIEW_TYPE_2D) out = e->view;
    }
    pthread_mutex_unlock(&lock);
    return out;
}
void vk_texpack_image_gone(GuestImage *g) {
    if (!g_n) return;
    pthread_mutex_lock(&lock);
    map_drop(g);
    pthread_mutex_unlock(&lock);
}
