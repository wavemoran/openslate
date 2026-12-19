// Touch decision logic for the AXS15231B vendor read: turns each 14-byte read
// into "which fingers are down, and where". No allocation, no I2C, no clock.
//
// A normal read is 00 NN P1 P2: byte 0 is 0, byte 1 the point count (1 or 2),
// then up to two 6-byte points. A point is EX XX IY YY tt tt: E the event in
// the top 2 bits of byte 0 (0 down, 1 lift, 2 contact), X the x high nibble
// and XX its low byte, I the finger id (high nibble of byte 2), Y the y high
// nibble and YY its low byte; the last 2 bytes are not used.
//
// Two fingers are followed by their id (0 and 1), not by slot: when the first
// finger lifts, the second one comes alone in the first slot. Three or more
// fingers were not tested (the read has room for two points).
//
// Rules (measured on the board, see docs/hardware.md "Touch reads"):
//   - An explicit lift releases that finger at once.
//   - A garbled read never starts a press.
//   - A clean read has count 1 or 2 and a good first point (id 0 or 1, in
//     range; a lift needs no range). A second point counts only if its id is 0
//     or 1 and differs from the first point's, it is in range and it is not at
//     the first point's position. A bad second point is ignored and does not
//     spoil the first one; it never creates or moves a press.
//   - A finger that is held but missing from a clean read keeps its press and
//     its point; SLATE_TOUCH_MISSING_READS such reads in a row release it (the
//     fallback for a lost lift while the other finger stays).
//   - While a finger is held, a garbled read keeps the press and the last
//     point. SLATE_TOUCH_RELEASE_READS garbled reads in a row release it (the
//     fallback for a lost lift).
//   - The point right after a garbled (or missing) read can jump, so it is
//     not used.
//   - While a finger is held, a read that lost its first 1 or 2 bytes is
//     recognized by shifting the frame, and accepted for that finger when a
//     point with its id is a contact or a lift, in range and within
//     SLATE_TOUCH_SHIFT_MAX_PX of its last point on both axes. A shifted frame
//     keeps or lifts each finger it lists. A shifted contact keeps the press
//     and resets the garbled count, but the point stays the last one, and the
//     read still counts as garbled for the "point right after" rule: it is the
//     same kind of corruption, and skipping one point costs nothing. 3 or more
//     bytes missing leave no event byte: that read stays garbled.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SLATE_TOUCH_FINGERS        2    // finger ids 0 and 1
#define SLATE_TOUCH_RELEASE_READS  6    // garbled reads in a row that count as a lift (about 100 ms)
#define SLATE_TOUCH_MISSING_READS  2    // clean reads in a row without a held finger that count as its lift
#define SLATE_TOUCH_SHIFT_MAX_PX   20   // a shifted frame may differ this much from the last point

typedef struct {
    bool pressed;
    int16_t x, y;   // the last accepted point (also kept after the release)
} slate_touch_state_t;

// The state of both fingers, indexed by finger id.
typedef struct {
    slate_touch_state_t finger[SLATE_TOUCH_FINGERS];
} slate_touch_result_t;

typedef struct {
    int16_t x, y;
    uint8_t garbled;         // garbled reads in a row while held
    uint8_t missing;         // clean reads in a row that did not list it while held
    bool held;
    bool after_garbled;      // the previous read was garbled (or missed it) while held
} slate_touch_finger_t;

typedef struct {
    int16_t width, height;   // points must be below these
    slate_touch_finger_t finger[SLATE_TOUCH_FINGERS];
} slate_touch_t;

void slate_touch_init(slate_touch_t *t, int16_t width, int16_t height);

// Feed one read. read_ok is false when the I2C transfer failed (buf is ignored).
slate_touch_result_t slate_touch_feed(slate_touch_t *t, const uint8_t *buf, size_t len, bool read_ok);

// True if any finger is pressed.
bool slate_touch_any_pressed(const slate_touch_result_t *r);

// ---- Poll rate ----
// How often the touch controller is read. Every pressed read goes back to the
// fast rate on the spot; the slow rate starts SLATE_TOUCH_POLL_LINGER_MS after
// the last pressed read. Held fingers are always polled fast, so the garbled
// read limit above (measured at the fast rate) stays valid.
#define SLATE_TOUCH_POLL_FAST_MS    16
#define SLATE_TOUCH_POLL_SLOW_MS    33
#define SLATE_TOUCH_POLL_LINGER_MS  5000

typedef struct {
    uint32_t last_ms;   // time of the last pressed read (or of init)
} slate_touch_poll_t;

// Starts fast: the board has just been switched on, or touched.
void slate_touch_poll_init(slate_touch_poll_t *p, uint32_t now_ms);

// Call after every read with whether a finger is down. Returns the period (ms)
// to wait before the next read. Wraparound is handled.
uint32_t slate_touch_poll_next(slate_touch_poll_t *p, bool pressed, uint32_t now_ms);

#ifdef __cplusplus
}
#endif
