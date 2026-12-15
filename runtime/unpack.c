// What's packed in a mod: its PNG pictures (runtime/vk/texpack.c) and the zip it came in (runtime/mods.c), with miniz's
// inflater (third_party/miniz: miniz 3.1.2's tinfl, MIT) in this one unit.
#include "unpack.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#else
#define make_dir(p) mkdir(p, 0755)
#endif

#include "../third_party/miniz/miniz_tinfl.c"

static uint8_t *read_file(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *d = len > 0 && len < (1l << 30) ? malloc((size_t)len) : NULL;
    if (d && fread(d, 1, (size_t)len, f) != (size_t)len) free(d), d = NULL;
    fclose(f);
    *n = d ? (size_t)len : 0;
    return d;
}
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

// ------------------------------------------------------------------ PNG -> RGBA8
static int paeth(int a, int b, int c) {
    int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
    return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
}
uint8_t *png_load(const char *path, uint32_t *w_out, uint32_t *h_out, char *why, size_t cap) {
    size_t n;
    uint8_t *f = read_file(path, &n), *idat = NULL, *raw = NULL, *out = NULL;
    size_t nidat = 0, nraw = 0;
    uint8_t pal[256][4];
    int npal = 0;
    uint32_t w = 0, h = 0;
    int depth = 0, type = 0, interlace = 0;
    int trns_gray = -1, trns_rgb[3] = {-1, -1, -1};
    for (int i = 0; i < 256; i++) pal[i][0] = pal[i][1] = pal[i][2] = 0, pal[i][3] = 255;
    if (!f || n < 8 || memcmp(f, "\x89PNG\r\n\x1a\n", 8)) { snprintf(why, cap, "not a PNG"); goto fail; }
    for (size_t p = 8; p + 12 <= n;) {
        uint32_t len = be32(f + p);
        const uint8_t *t = f + p + 4, *d = f + p + 8;
        if (p + 12 + len > n) break;
        if (!memcmp(t, "IHDR", 4) && len >= 13) w = be32(d), h = be32(d + 4), depth = d[8], type = d[9], interlace = d[12];
        else if (!memcmp(t, "PLTE", 4)) for (npal = 0; npal < 256 && (uint32_t)npal * 3 + 2 < len; npal++) memcpy(pal[npal], d + npal * 3, 3);
        else if (!memcmp(t, "tRNS", 4)) {
            if (type == 3) for (uint32_t i = 0; i < len && i < 256; i++) pal[i][3] = d[i];
            else if (type == 0 && len >= 2) trns_gray = d[1];
            else if (type == 2 && len >= 6) trns_rgb[0] = d[1], trns_rgb[1] = d[3], trns_rgb[2] = d[5];
        } else if (!memcmp(t, "IDAT", 4)) {
            uint8_t *m = realloc(idat, nidat + len);
            if (!m) goto fail;
            idat = m, memcpy(idat + nidat, d, len), nidat += len;
        } else if (!memcmp(t, "IEND", 4)) break;
        p += 12 + len;
    }
    if (!w || !h || w > 16384 || h > 16384) { snprintf(why, cap, "no size"); goto fail; }
    if (interlace) { snprintf(why, cap, "interlaced (save it again without interlacing)"); goto fail; }
    const int ch = type == 0 ? 1 : type == 2 ? 3 : type == 3 ? 1 : type == 4 ? 2 : type == 6 ? 4 : 0;
    if (!ch || (depth != 8 && depth != 16 && !(depth < 8 && (type == 0 || type == 3)))) { snprintf(why, cap, "color type %d, %d bits", type, depth); goto fail; }
    const size_t bits = (size_t)ch * (size_t)depth, stride = (w * bits + 7) / 8, bpp = bits >= 8 ? bits / 8 : 1;
    raw = tinfl_decompress_mem_to_heap(idat, nidat, &nraw, TINFL_FLAG_PARSE_ZLIB_HEADER);
    if (!raw || nraw < (stride + 1) * h) { snprintf(why, cap, "its data doesn't unpack"); goto fail; }
    out = malloc((size_t)w * h * 4);
    uint8_t *prev = calloc(stride, 1), *line = malloc(stride);
    if (!out || !prev || !line) { free(prev), free(line); goto fail; }
    for (uint32_t y = 0; y < h; y++) {
        const uint8_t *s = raw + y * (stride + 1);
        const int ft = s[0];
        for (size_t x = 0; x < stride; x++) {
            int a = x >= bpp ? line[x - bpp] : 0, b = prev[x], c = x >= bpp ? prev[x - bpp] : 0, v = s[1 + x];
            line[x] = (uint8_t)(ft == 1 ? v + a : ft == 2 ? v + b : ft == 3 ? v + (a + b) / 2 : ft == 4 ? v + paeth(a, b, c) : v);
        }
        for (uint32_t x = 0; x < w; x++) {
            uint8_t *o = out + ((size_t)y * w + x) * 4;
            int v[4] = {0, 0, 0, 255};
            if (depth < 8) {
                const int per = 8 / depth, sh = (per - 1 - (int)(x % (uint32_t)per)) * depth, idx = (line[x / (uint32_t)per] >> sh) & ((1 << depth) - 1);
                if (type == 3) v[0] = pal[idx][0], v[1] = pal[idx][1], v[2] = pal[idx][2], v[3] = pal[idx][3];
                else v[0] = v[1] = v[2] = idx * 255 / ((1 << depth) - 1);
            } else {
                const uint8_t *q = line + (size_t)x * bpp;
                const int step = depth / 8;  // (16 bits: the high byte)
                for (int k = 0; k < ch; k++) v[k] = q[k * step];
                if (type == 3) { const int i = v[0]; v[0] = pal[i][0], v[1] = pal[i][1], v[2] = pal[i][2], v[3] = pal[i][3]; }
                else if (type == 0) v[3] = v[0] == trns_gray ? 0 : 255, v[1] = v[2] = v[0];
                else if (type == 4) v[3] = v[1], v[1] = v[2] = v[0];
                else if (type == 2) v[3] = v[0] == trns_rgb[0] && v[1] == trns_rgb[1] && v[2] == trns_rgb[2] ? 0 : 255;
            }
            for (int k = 0; k < 4; k++) o[k] = (uint8_t)v[k];
        }
        memcpy(prev, line, stride);
    }
    free(prev), free(line), free(raw), free(idat), free(f);
    *w_out = w, *h_out = h;
    return out;
fail:
    free(out), free(raw), free(idat), free(f);
    if (why && cap && !why[0]) snprintf(why, cap, "can't be read");
    return NULL;
}

// ------------------------------------------------------------------ a zip, unpacked into a folder
static bool safe_name(const char *s) {  // (stays inside the folder)
    if (!*s || *s == '/' || *s == '\\' || strchr(s, ':')) return false;
    for (const char *p = s; *p;) {
        const size_t l = strcspn(p, "/\\");
        if (l == 2 && p[0] == '.' && p[1] == '.') return false;
        p += l + (p[l] != 0);
    }
    return true;
}
static void make_dirs(char *path) {  // every folder of path but the last part
    for (char *p = path + 1; *p; p++)
        if (*p == '/') { *p = 0; make_dir(path); *p = '/'; }
}
bool zip_extract(const char *zip, const char *dir, int *files, char *why, size_t cap) {
    size_t n;
    uint8_t *z = read_file(zip, &n);
    *files = 0;
    if (!z || n < 22) { snprintf(why, cap, "can't be read"); free(z); return false; }
    size_t e = n - 22;
    while (e > 0 && n - e < 65557 && le32(z + e) != 0x06054b50) e--;
    if (le32(z + e) != 0x06054b50) { snprintf(why, cap, "not a zip"); free(z); return false; }
    const uint32_t count = le16(z + e + 10), cd = le32(z + e + 16);
    make_dir(dir);
    bool ok = true;
    size_t p = cd;
    for (uint32_t i = 0; i < count && ok; i++) {
        if (p + 46 > n || le32(z + p) != 0x02014b50) { snprintf(why, cap, "its list is broken"); ok = false; break; }
        const uint16_t method = le16(z + p + 10), flags = le16(z + p + 8), nl = le16(z + p + 28), xl = le16(z + p + 30), cl = le16(z + p + 32);
        const uint32_t csize = le32(z + p + 20), usize = le32(z + p + 24), lho = le32(z + p + 42);
        char name[600];
        snprintf(name, sizeof name, "%.*s", (int)(nl < 590 ? nl : 590), (const char *)z + p + 46);
        p += 46 + (size_t)nl + xl + cl;
        for (char *c = name; *c; c++) if (*c == '\\') *c = '/';
        if (!safe_name(name)) continue;
        char out[1700];
        snprintf(out, sizeof out, "%s/%s", dir, name);
        if (name[strlen(name) - 1] == '/') { make_dirs(out); continue; }
        if (flags & 1) { snprintf(why, cap, "it's encrypted"); ok = false; break; }
        if (csize == 0xFFFFFFFFu || usize == 0xFFFFFFFFu || lho + 30 > n || le32(z + lho) != 0x04034b50) { snprintf(why, cap, "too big for this unpacker (zip64)"); ok = false; break; }
        const size_t at = lho + 30 + le16(z + lho + 26) + le16(z + lho + 28);
        if (at + csize > n) { snprintf(why, cap, "cut short"); ok = false; break; }
        uint8_t *data = NULL;
        if (method == 0) data = z + at;
        else if (method == 8) {
            data = malloc(usize ? usize : 1);
            if (!data || tinfl_decompress_mem_to_mem(data, usize, z + at, csize, 0) != usize) { snprintf(why, cap, "%s doesn't unpack", name); free(data); ok = false; break; }
        } else { snprintf(why, cap, "packed in a way this unpacker doesn't know (%u)", method); ok = false; break; }
        make_dirs(out);
        FILE *f = fopen(out, "wb");
        if (!f || fwrite(data, 1, usize, f) != usize) { snprintf(why, cap, "can't write %s", out); ok = false; }
        if (f) fclose(f);
        if (method) free(data);
        if (ok) ++*files;
    }
    free(z);
    return ok;
}
