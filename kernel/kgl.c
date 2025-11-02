#include <kgl.h>
#include <klib.h>
#include <stdint.h>


void mg_set_pixel(vbe_mode_info_structure_t *fb, uint32_t x, uint32_t y, uint32_t color) {
    if (!fb) return;
    if (x >= fb->width || y >= fb->height) return;

    uint8_t *base = (uint8_t*)(uintptr_t)fb->framebuffer;
    uint32_t bytes_per_pixel = fb->bpp / 8;
    uint32_t offset = y * fb->pitch + x * bytes_per_pixel;

    switch (fb->bpp) {
        case 32: {
            uint32_t *pixel = (uint32_t*)(base + offset);
            *pixel = color;
            break;
        }

        case 24: {
            // 24-bit: usually BGR order in VESA linear framebuffer
            base[offset + 0] = (uint8_t)(color & 0xFF);         // Blue
            base[offset + 1] = (uint8_t)((color >> 8) & 0xFF);  // Green
            base[offset + 2] = (uint8_t)((color >> 16) & 0xFF); // Red
            break;
        }

        case 16: {
            // Convert 0xRRGGBB -> RGB565
            uint8_t r = (color >> 16) & 0xFF;
            uint8_t g = (color >> 8) & 0xFF;
            uint8_t b = color & 0xFF;
            uint16_t packed = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
            *(uint16_t*)(base + offset) = packed;
            break;
        }

        default:
            // Unsupported mode — do nothing
            break;
    }
}
