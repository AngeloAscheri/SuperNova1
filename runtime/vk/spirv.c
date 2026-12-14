// The game writes its shaders as SPIR-V itself (Hagi turns the Wii GPU's state into them), and the console's driver lets
// through three things others needn't (the validation layer's errors, 2026-12-13). Each module is put right as it's made:
//   - ArrayStride given to a structure's member (the push constants' array of 8 ints) instead of to the array type;
//   - a matrix member with a stride but neither ColMajor nor RowMajor (the vertex shaders' projection);
//   - a fragment shader's second color, the dual source blending's other input, at location 1 of a pass with one color
//     attachment: it's location 0, index 1.
#include <stdlib.h>
#include <string.h>

#include "vk.h"

enum { OP_TYPE_MATRIX = 24, OP_TYPE_ARRAY = 28, OP_TYPE_STRUCT = 30, OP_TYPE_POINTER = 32, OP_FUNCTION = 54, OP_VARIABLE = 59,
       OP_DECORATE = 71, OP_MEMBER_DECORATE = 72, OP_ENTRY_POINT = 15 };
enum { DEC_ROW_MAJOR = 4, DEC_COL_MAJOR = 5, DEC_ARRAY_STRIDE = 6, DEC_MATRIX_STRIDE = 7, DEC_LOCATION = 30, DEC_INDEX = 32 };
enum { STORAGE_OUTPUT = 3, MODEL_FRAGMENT = 4 };

// Indirect texturing works in texels: its coordinates are the texture's size as the game has it (a uniform, times the
// game's own upscaling: a push constant) times the coordinate, plus the offset, over the size the texture says it has.
// With a target's twin (scale.c) that's another size, and the picture behind water shrank into a corner. The size it
// divides by is made the one it multiplied with. Changes w in place; how many.
enum { OP_EXT_INST = 12, OP_LOAD = 61, OP_COPY = 83, OP_QUERY_LOD = 103, OP_STOF = 111, OP_FDIV = 136, OP_VEC_SCALAR = 142, OP_FUNCTION_END = 56 };
static uint32_t find_size(const uint32_t *w, const uint32_t *def, uint32_t bound, uint32_t id, int depth) {
    if (id >= bound || !def[id] || depth > 14) return 0;
    const uint32_t *d = w + def[id];
    uint32_t op = d[0] & 0xFFFF, n = d[0] >> 16;
    if (op == OP_VEC_SCALAR && d[3] < bound && d[4] < bound && def[d[3]] && def[d[4]] && (w[def[d[3]]] & 0xFFFF) == OP_LOAD &&
        (w[def[d[4]]] & 0xFFFF) == OP_STOF)
        return id;
    if (op < 79 && op != OP_EXT_INST) return 0;
    for (uint32_t i = op == OP_EXT_INST ? 5 : 3; i < n; i++) {
        uint32_t r = find_size(w, def, bound, d[i], depth + 1);
        if (r) return r;
    }
    return 0;
}
static int fix_texture_sizes(uint32_t *w, size_t n) {
    uint32_t bound = w[3];
    uint32_t *def = calloc(bound, 4);  // an id's instruction, in function bodies
    if (!def) return 0;
    bool body = false;
    int done = 0;
    for (size_t i = 5, wc; i < n; i += wc) {
        uint32_t op = w[i] & 0xFFFF;
        wc = w[i] >> 16;
        if (!wc || i + wc > n) break;
        if (op == OP_FUNCTION) body = true;
        if (!body || wc < 4) continue;
        if (op == 62 || op == 246 || op == 247 || op == 250 || op == 251) continue;  // (no result: stores, merges, branches)
        if (w[i + 2] < bound) def[w[i + 2]] = (uint32_t)i;
        if (op != OP_FDIV || w[i + 4] >= bound || !def[w[i + 4]]) continue;
        const uint32_t *den = w + def[w[i + 4]];
        if ((den[0] & 0xFFFF) != OP_VEC_SCALAR || den[3] >= bound || !def[den[3]]) continue;
        uint32_t *conv = w + def[den[3]];
        if ((conv[0] & 0xFFFF) != OP_STOF || conv[3] >= bound || !def[conv[3]] || (w[def[conv[3]]] & 0xFFFF) != OP_QUERY_LOD) continue;
        uint32_t size = find_size(w, def, bound, w[i + 3], 0);
        if (!size || def[size] > def[den[3]] || w[def[size] + 1] != conv[1]) continue;
        conv[0] = 4u << 16 | OP_COPY, conv[3] = size;
        done++;
    }
    free(def);
    return done;
}

// The vertex shaders pick one of four uniform buffers of matrices by each vertex's own matrix number, which SPIR-V must
// say (NonUniform): without it AMD's GPUs read one vertex's buffer for a whole group of them, and everything with bones
// exploded. The module with those said, o its new size (free the old); the same one when there are none.
enum { OP_CAPABILITY = 17, OP_EXTENSION = 10, OP_CONSTANT = 43, OP_ACCESS_CHAIN = 65, OP_IN_BOUNDS_CHAIN = 66, STORAGE_UNIFORM = 2,
       CAP_NONUNIFORM = 5301, CAP_UBO_NONUNIFORM = 5306, DEC_NONUNIFORM = 5300 };
static uint32_t *say_nonuniform(uint32_t *w, size_t *o) {
    size_t n = *o;
    uint32_t bound = w[3];
    typedef struct { uint32_t op, at; bool said; } Id;
    Id *id = calloc(bound, sizeof *id);
    uint32_t *ids = malloc(n * 4), nids = 0;
    size_t caps = 5, types = 0;
    if (!id || !ids) { free(id), free(ids); return w; }
    for (size_t i = 5, wc; i < n; i += wc) {
        uint32_t op = w[i] & 0xFFFF;
        wc = w[i] >> 16;
        if (!wc || i + wc > n) break;
        if (op == OP_CAPABILITY) caps = i + wc;
        if (!types && op >= 19 && op <= 39) types = i;
        uint32_t r = op >= 19 && op <= 33 ? w[i + 1] : (op == OP_VARIABLE || op == OP_CONSTANT) ? w[i + 2] : 0;
        if (r && r < bound) id[r].op = op, id[r].at = (uint32_t)i;
        if ((op != OP_ACCESS_CHAIN && op != OP_IN_BOUNDS_CHAIN) || wc < 5 || w[i + 3] >= bound || id[w[i + 3]].op != OP_VARIABLE) continue;
        const uint32_t *var = w + id[w[i + 3]].at;
        if (var[3] != STORAGE_UNIFORM || var[1] >= bound || id[var[1]].op != OP_TYPE_POINTER) continue;
        uint32_t to = w[id[var[1]].at + 3], index = w[i + 4];
        if (to >= bound || id[to].op != OP_TYPE_ARRAY || index >= bound || id[index].op == OP_CONSTANT) continue;
        if (!id[index].said) id[index].said = true, ids[nids++] = index;
        ids[nids++] = w[i + 2];
    }
    free(id);
    if (!nids || !types) { free(ids); return w; }
    static const char ext[] = "SPV_EXT_descriptor_indexing";  // (28 bytes with its end: 7 words)
    uint32_t *out = malloc((n + 4 + 8 + nids * 3) * 4);
    if (!out) { free(ids); return w; }
    size_t k = 0;
    memcpy(out, w, caps * 4), k = caps;
    out[k++] = 2u << 16 | OP_CAPABILITY, out[k++] = CAP_NONUNIFORM;
    out[k++] = 2u << 16 | OP_CAPABILITY, out[k++] = CAP_UBO_NONUNIFORM;
    out[k++] = 8u << 16 | OP_EXTENSION, memcpy(out + k, ext, sizeof ext), k += sizeof ext / 4;
    memcpy(out + k, w + caps, (types - caps) * 4), k += types - caps;
    for (uint32_t i = 0; i < nids; i++) out[k++] = 3u << 16 | OP_DECORATE, out[k++] = ids[i], out[k++] = DEC_NONUNIFORM;
    memcpy(out + k, w + types, (n - types) * 4), k += n - types;
    free(ids);
    free(w);
    *o = k;
    return out;
}

bool vk_spirv_nonuniform;  // the device reads uniform buffers that way (device.c)

// A fixed copy of the module (free it), or NULL: nothing to change
uint32_t *vk_spirv_fix(const uint32_t *w, size_t n, size_t *out_n) {
    if (n < 5 || w[0] != 0x07230203) return NULL;
    uint32_t bound = w[3];
    if (bound > 1u << 20) return NULL;
    typedef struct { uint32_t op, at; bool stride, output, loc1; } Id;  // at: its defining instruction
    Id *id = calloc(bound, sizeof *id);
    if (!id) return NULL;
    bool fragment = false;
    uint32_t adds = 0, drops = 0;
    for (size_t i = 5, wc; i < n; i += wc) {  // what each id is
        uint32_t op = w[i] & 0xFFFF;
        wc = w[i] >> 16;
        if (!wc || i + wc > n || op == OP_FUNCTION) break;
        if (op == OP_ENTRY_POINT && w[i + 1] == MODEL_FRAGMENT) fragment = true;
        if ((op == OP_TYPE_MATRIX || op == OP_TYPE_ARRAY || op == OP_TYPE_STRUCT) && w[i + 1] < bound) id[w[i + 1]].op = op, id[w[i + 1]].at = (uint32_t)i;
        if (op == OP_VARIABLE && wc >= 4 && w[i + 2] < bound && w[i + 3] == STORAGE_OUTPUT) id[w[i + 2]].output = true;
        if (op == OP_DECORATE && wc >= 4 && w[i + 1] < bound) {
            if (w[i + 2] == DEC_ARRAY_STRIDE) id[w[i + 1]].stride = true;
            if (w[i + 2] == DEC_LOCATION && w[i + 3] == 1) id[w[i + 1]].loc1 = true;
        }
    }
    uint32_t *out = malloc((n + 4 * n / 3 + 16) * 4);  // (each change adds at most 4 words for an instruction of 4 or more)
    if (!out) { free(id); return NULL; }
    size_t o = 5;
    memcpy(out, w, 5 * 4);
    bool body = false;
    for (size_t i = 5, wc; i < n; i += wc) {
        uint32_t op = w[i] & 0xFFFF;
        wc = w[i] >> 16;
        if (!wc || i + wc > n) { memcpy(out + o, w + i, (n - i) * 4); o += n - i; break; }
        if (op == OP_FUNCTION) body = true;
        if (!body && op == OP_MEMBER_DECORATE && wc >= 5 && w[i + 1] < bound && id[w[i + 1]].op == OP_TYPE_STRUCT) {
            uint32_t at = id[w[i + 1]].at, members = (w[at] >> 16) - 2, m = w[i + 2], type = m < members ? w[at + 2 + m] : 0;
            if (w[i + 3] == DEC_ARRAY_STRIDE) {  // on the member's type instead
                drops++;
                if (type && type < bound && id[type].op == OP_TYPE_ARRAY && !id[type].stride) {
                    id[type].stride = true;
                    out[o++] = 4u << 16 | OP_DECORATE, out[o++] = type, out[o++] = DEC_ARRAY_STRIDE, out[o++] = w[i + 4];
                }
                continue;
            }
            if (w[i + 3] == DEC_MATRIX_STRIDE) {  // (a majority of its own: anywhere among the annotations)
                bool has = false;
                for (size_t j = 5, c; j < n && !has; j += c) {
                    c = w[j] >> 16;
                    if (!c || (w[j] & 0xFFFF) == OP_FUNCTION) break;
                    has = (w[j] & 0xFFFF) == OP_MEMBER_DECORATE && c >= 4 && w[j + 1] == w[i + 1] && w[j + 2] == m &&
                          (w[j + 3] == DEC_COL_MAJOR || w[j + 3] == DEC_ROW_MAJOR);
                }
                if (!has) {
                    adds++;
                    out[o++] = 4u << 16 | OP_MEMBER_DECORATE, out[o++] = w[i + 1], out[o++] = m, out[o++] = DEC_COL_MAJOR;
                }
            }
        }
        if (!body && fragment && op == OP_DECORATE && wc >= 4 && w[i + 2] == DEC_LOCATION && w[i + 3] == 1 && w[i + 1] < bound && id[w[i + 1]].output) {
            adds++;
            out[o++] = 4u << 16 | OP_DECORATE, out[o++] = w[i + 1], out[o++] = DEC_LOCATION, out[o++] = 0;
            out[o++] = 4u << 16 | OP_DECORATE, out[o++] = w[i + 1], out[o++] = DEC_INDEX, out[o++] = 1;
            continue;
        }
        memcpy(out + o, w + i, wc * 4);
        o += wc;
    }
    free(id);
    if (fragment) adds += (uint32_t)fix_texture_sizes(out, o);
    else if (vk_spirv_nonuniform) {
        size_t was = o;
        out = say_nonuniform(out, &o);
        adds += o != was;
    }
    if (!adds && !drops) { free(out); return NULL; }
    *out_n = o;
    return out;
}
