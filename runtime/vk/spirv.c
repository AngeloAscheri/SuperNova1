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
    if (!adds && !drops) { free(out); return NULL; }
    *out_n = o;
    return out;
}
