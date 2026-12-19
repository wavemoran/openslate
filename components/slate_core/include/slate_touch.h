// Touch decision logic for the AXS15231B vendor read: turns each 14-byte read
// into "finger down or up, and where". No allocation, no I2C, no clock.
//
// A normal read starts 00 01 EX XX YY YY: byte 0 is 0, byte 1 the point count
// (1 or 2), byte 2 the event in its top 2 bits (0 down, 1 lift, 2 contact) and
// the x high nibble, byte 3 x low, byte 4 the y high nibble, byte 5 y low.
//
// Rules (measured on the board, see docs/hardware.md "Touch reads"):
//   - An explicit lift releases at once.
//   - A garbled read never starts a press.
//   - While a finger is held, a garbled read keeps the press and the last
//     point. SLATE_TOUCH_RELEASE_READS garbled reads in a row release it (the
//     fallback for a lost lift).
//   - The point right after a garbled read can jump, so it is not used.
//   - While a finger is held, a read that lost its first 1 or 2 bytes is
//     recognized by shifting the frame, and accepted when it is a contact or a
//     lift, in range and within SLATE_TOUCH_SHIFT_MAX_PX of the last point on
//     both axes. A shifted contact keeps the press and resets the garbled
//     count, but the point stays the last one, and the read still counts as
//     garbled for the "point right after" rule: it is the same kind of
//     corruption, and skipping one point costs nothing. 3 or more bytes
//     missing leave no event byte: that read stays garbled.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SLATE_TOUCH_RELEASE_READS  6    // garbled reads in a row that count as a lift (about 100 ms)
#define SLATE_TOUCH_SHIFT_MAX_PX   20   // a shifted frame may differ this much from the last point

typedef struct {
    bool pressed;
    int16_t x, y;   // the last accepted point (also kept after the release)
} slate_touch_state_t;

typedef struct {
    int16_t width, height;   // points must be below these
    int16_t x, y;
    uint8_t garbled;         // garbled reads in a row while held
    bool held;
    bool after_garbled;      // the previous read was garbled while held
} slate_touch_t;

void slate_touch_init(slate_touch_t *t, int16_t width, int16_t height);

// Feed one read. read_ok is false when the I2C transfer failed (buf is ignored).
slate_touch_state_t slate_touch_feed(slate_touch_t *t, const uint8_t *buf, size_t len, bool read_ok);

#ifdef __cplusplus
}
#endif
