// The picture's shape (runtime/hle/picture.c).
#pragma once
#include <stdbool.h>
#include <stdint.h>

void picture_window(uint32_t w, uint32_t h);  // each presented frame: the window's size in pixels
float picture_shape(void);                    // the picture's width over 16:9's: 0.75 (4:3) .. 1 (16:9) .. 2 (32:9)
