#include "frame_pack.h"

static inline uint16_t px(uint16_t v, bool swap)
{
    return swap ? (uint16_t)((v >> 8) | (v << 8)) : v;
}

void frame_pack_strip(const uint16_t *src, lv_display_rotation_t rotation, int y0, int rows,
                      uint16_t *dst, bool swap_bytes)
{
    const int w = FRAME_NATIVE_W;
    const int h = FRAME_NATIVE_H;
    switch (rotation) {
    case LV_DISPLAY_ROTATION_90:
        // Native (nx, ny) shows logical (X, Y) = (h - 1 - ny, nx). The inner loop
        // walks ny, which is contiguous in the source row Y = nx.
        for (int nx = 0; nx < w; nx++) {
            const uint16_t *row = src + (size_t)nx * h;
            for (int ny = y0; ny < y0 + rows; ny++) {
                dst[(size_t)(ny - y0) * w + nx] = px(row[h - 1 - ny], swap_bytes);
            }
        }
        break;
    case LV_DISPLAY_ROTATION_270:
        // Native (nx, ny) shows logical (X, Y) = (ny, w - 1 - nx).
        for (int nx = 0; nx < w; nx++) {
            const uint16_t *row = src + (size_t)(w - 1 - nx) * h;
            for (int ny = y0; ny < y0 + rows; ny++) {
                dst[(size_t)(ny - y0) * w + nx] = px(row[ny], swap_bytes);
            }
        }
        break;
    case LV_DISPLAY_ROTATION_180:
        for (int ny = y0; ny < y0 + rows; ny++) {
            const uint16_t *row = src + (size_t)(h - 1 - ny) * w;
            for (int nx = 0; nx < w; nx++) {
                dst[(size_t)(ny - y0) * w + nx] = px(row[w - 1 - nx], swap_bytes);
            }
        }
        break;
    default:
        for (int ny = y0; ny < y0 + rows; ny++) {
            const uint16_t *row = src + (size_t)ny * w;
            for (int nx = 0; nx < w; nx++) {
                dst[(size_t)(ny - y0) * w + nx] = px(row[nx], swap_bytes);
            }
        }
        break;
    }
}
