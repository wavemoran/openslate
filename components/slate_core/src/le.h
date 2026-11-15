// Little-endian byte helpers shared by the saved-state encoders (private).
#pragma once

#include <stdint.h>

static inline void slate_put_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static inline void slate_put_u32(uint8_t *p, uint32_t v)
{
    slate_put_u16(p, (uint16_t)v);
    slate_put_u16(p + 2, (uint16_t)(v >> 16));
}

static inline uint16_t slate_get_u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static inline uint32_t slate_get_u32(const uint8_t *p)
{
    return slate_get_u16(p) | ((uint32_t)slate_get_u16(p + 2) << 16);
}
