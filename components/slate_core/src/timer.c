#include "slate_timer.h"

#include <stdio.h>
#include <string.h>

#include "le.h"

static const uint8_t MAGIC[4] = { 'O', 'S', 'T', 'M' };
#define TIMER_VERSION 1
#define CRC_OFFSET    16

void slate_timer_init(slate_timer_t *timer, uint32_t duration_ms)
{
    timer->duration_ms = duration_ms;
    timer->elapsed_ms = 0;
    timer->run_started_ms = 0;
    timer->state = SLATE_TIMER_IDLE;
}

void slate_timer_set_duration(slate_timer_t *timer, uint32_t duration_ms)
{
    timer->duration_ms = duration_ms;
}

void slate_timer_start(slate_timer_t *timer, uint32_t now_ms)
{
    if (timer->state == SLATE_TIMER_RUNNING) {
        return;
    }
    timer->run_started_ms = now_ms;
    timer->state = SLATE_TIMER_RUNNING;
}

void slate_timer_pause(slate_timer_t *timer, uint32_t now_ms)
{
    if (timer->state != SLATE_TIMER_RUNNING) {
        return;
    }
    timer->elapsed_ms = slate_timer_elapsed_ms(timer, now_ms);
    timer->state = SLATE_TIMER_PAUSED;
}

void slate_timer_reset(slate_timer_t *timer)
{
    timer->elapsed_ms = 0;
    timer->run_started_ms = 0;
    timer->state = SLATE_TIMER_IDLE;
}

bool slate_timer_running(const slate_timer_t *timer)
{
    return timer->state == SLATE_TIMER_RUNNING;
}

uint32_t slate_timer_elapsed_ms(const slate_timer_t *timer, uint32_t now_ms)
{
    if (timer->state != SLATE_TIMER_RUNNING) {
        return timer->elapsed_ms;
    }
    return timer->elapsed_ms + (now_ms - timer->run_started_ms);
}

int32_t slate_timer_remaining_ms(const slate_timer_t *timer, uint32_t now_ms)
{
    int64_t remaining = (int64_t)timer->duration_ms - (int64_t)slate_timer_elapsed_ms(timer, now_ms);
    if (remaining > INT32_MAX) {
        return INT32_MAX;
    }
    if (remaining < INT32_MIN) {
        return INT32_MIN;
    }
    return (int32_t)remaining;
}

bool slate_timer_overtime(const slate_timer_t *timer, uint32_t now_ms)
{
    return slate_timer_remaining_ms(timer, now_ms) < 0;
}

size_t slate_timer_format(int32_t remaining_ms, char *buf, size_t cap)
{
    // Format into scratch space so a too-small buf is never written.
    char text[SLATE_TIMER_TEXT_MAX];
    int n;
    if (remaining_ms >= 0) {
        // Widen first: remaining_ms + 999 can exceed INT32_MAX.
        uint32_t secs = (uint32_t)(((int64_t)remaining_ms + 999) / 1000);
        n = snprintf(text, sizeof(text), "%02u:%02u", (unsigned)(secs / 60), (unsigned)(secs % 60));
    } else {
        uint32_t secs = (uint32_t)((-(int64_t)remaining_ms) / 1000);
        n = snprintf(text, sizeof(text), "+%02u:%02u", (unsigned)(secs / 60), (unsigned)(secs % 60));
    }
    size_t len = (size_t)n;
    if (len >= cap) {
        return 0;
    }
    memcpy(buf, text, len + 1);
    return len;
}

size_t slate_timer_encode(const slate_timer_t *timer, uint32_t now_ms, uint8_t *buf, size_t cap)
{
    if (cap < SLATE_TIMER_STATE_SIZE) {
        return 0;
    }
    memset(buf, 0, SLATE_TIMER_STATE_SIZE);
    memcpy(buf, MAGIC, sizeof(MAGIC));
    buf[4] = TIMER_VERSION;
    buf[5] = (uint8_t)timer->state;
    slate_put_u32(buf + 8, timer->duration_ms);
    slate_put_u32(buf + 12, slate_timer_elapsed_ms(timer, now_ms));
    slate_put_u32(buf + CRC_OFFSET, slate_crc32(buf, CRC_OFFSET));
    return SLATE_TIMER_STATE_SIZE;
}

slate_state_result_t slate_timer_decode(const uint8_t *buf, size_t len, slate_timer_t *timer)
{
    if (len != SLATE_TIMER_STATE_SIZE) {
        return SLATE_STATE_ERR_SIZE;
    }
    if (memcmp(buf, MAGIC, sizeof(MAGIC)) != 0) {
        return SLATE_STATE_ERR_MAGIC;
    }
    if (buf[4] != TIMER_VERSION) {
        return SLATE_STATE_ERR_VERSION;
    }
    if (slate_get_u32(buf + CRC_OFFSET) != slate_crc32(buf, CRC_OFFSET)) {
        return SLATE_STATE_ERR_CRC;
    }
    uint8_t state = buf[5];
    uint32_t duration_ms = slate_get_u32(buf + 8);
    uint32_t elapsed_ms = slate_get_u32(buf + 12);
    if (state > SLATE_TIMER_PAUSED || duration_ms == 0) {
        return SLATE_STATE_ERR_INVALID;
    }
    if (state == SLATE_TIMER_IDLE && elapsed_ms != 0) {
        return SLATE_STATE_ERR_INVALID;
    }
    timer->duration_ms = duration_ms;
    timer->elapsed_ms = elapsed_ms;
    timer->run_started_ms = 0;
    timer->state = (state == SLATE_TIMER_IDLE) ? SLATE_TIMER_IDLE : SLATE_TIMER_PAUSED;
    return SLATE_STATE_OK;
}

const char *slate_timer_reset_note(bool timer_enabled, bool running)
{
    if (!timer_enabled) {
        return NULL;
    }
    return running ? "Timer keeps running" : "Timer stays paused";
}
