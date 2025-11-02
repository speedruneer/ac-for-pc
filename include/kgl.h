#ifndef MINIGL_H
#define MINIGL_H

#include <stdint.h>
#include "klib.h"  // your vbe_mode_info_structure_t

// Draw a pixel at (x, y) with color
void mg_set_pixel(vbe_mode_info_structure_t *fb, uint32_t x, uint32_t y, uint32_t color);

#endif
