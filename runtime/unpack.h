// A PNG's pixels and a zip's files (runtime/unpack.c)
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// RGBA8, rows top to bottom (malloc'd; NULL: why says why)
uint8_t *png_load(const char *path, uint32_t *w, uint32_t *h, char *why, size_t cap);
// every file of the zip into dir (made); files: how many were written
bool zip_extract(const char *zip, const char *dir, int *files, char *why, size_t cap);

#ifdef __cplusplus
}
#endif
