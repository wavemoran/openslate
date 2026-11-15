#include "slate_history.h"

#include <string.h>

#include "le.h"
#include "slate_game.h"

static const uint8_t MAGIC[4] = { 'O', 'S', 'H', 'S' };
#define HISTORY_VERSION 1
#define HEADER_SIZE     7
#define ENTRY_SIZE      11
#define CRC_SIZE        4

// Ring index of the entry `offset` places after the oldest.
static uint16_t slot(const slate_history_t *history, uint16_t offset)
{
    return (uint16_t)((history->start + offset) % SLATE_HISTORY_CAPACITY);
}

void slate_history_clear(slate_history_t *history)
{
    history->start = 0;
    history->count = 0;
    history->can_combine = false;
}

void slate_history_init(slate_history_t *history, uint32_t combine_ms)
{
    slate_history_clear(history);
    history->combine_ms = combine_ms;
    history->last_change_ms = 0;
}

static bool args_valid(uint8_t player, slate_hist_kind_t kind, uint8_t source)
{
    if (player >= SLATE_MAX_PLAYERS || (unsigned)kind >= SLATE_HIST_KIND_COUNT) {
        return false;
    }
    return kind != SLATE_HIST_COMMANDER || (source < SLATE_MAX_PLAYERS && source != player);
}

void slate_history_record(slate_history_t *history, uint8_t player, slate_hist_kind_t kind,
                          uint8_t source, int16_t delta, int16_t total, uint32_t now_ms,
                          uint32_t game_time_s)
{
    if (delta == 0 || !args_valid(player, kind, source)) {
        return;
    }
    if (kind != SLATE_HIST_COMMANDER) {
        source = SLATE_HISTORY_NO_SOURCE;
    }
    if (history->can_combine && history->count > 0 &&
        now_ms - history->last_change_ms < history->combine_ms) {
        slate_history_entry_t *newest =
            &history->entries[slot(history, (uint16_t)(history->count - 1))];
        if (newest->player == player && newest->kind == kind && newest->source == source) {
            int32_t sum = (int32_t)newest->delta + delta;
            if (sum > INT16_MAX) {
                sum = INT16_MAX;
            } else if (sum < INT16_MIN) {
                sum = INT16_MIN;
            }
            if (sum == 0) {
                history->count--;
                history->can_combine = false;
                return;
            }
            newest->delta = (int16_t)sum;
            newest->total = total;
            history->last_change_ms = now_ms;
            return;
        }
    }

    const slate_history_entry_t entry = {
        .player = player, .kind = (uint8_t)kind, .source = source,
        .delta = delta, .total = total, .time_s = game_time_s,
    };
    if (history->count == SLATE_HISTORY_CAPACITY) {
        history->entries[history->start] = entry;
        history->start = slot(history, 1);
    } else {
        history->entries[slot(history, history->count)] = entry;
        history->count++;
    }
    history->last_change_ms = now_ms;
    history->can_combine = true;
}

uint16_t slate_history_count(const slate_history_t *history)
{
    return history->count;
}

const slate_history_entry_t *slate_history_get(const slate_history_t *history, uint16_t index)
{
    if (index >= history->count) {
        return NULL;
    }
    return &history->entries[slot(history, (uint16_t)(history->count - 1 - index))];
}

size_t slate_history_encode(const slate_history_t *history, uint8_t *buf, size_t cap)
{
    const size_t size = HEADER_SIZE + ENTRY_SIZE * (size_t)history->count + CRC_SIZE;
    if (cap < size) {
        return 0;
    }
    memcpy(buf, MAGIC, sizeof(MAGIC));
    buf[4] = HISTORY_VERSION;
    slate_put_u16(buf + 5, history->count);
    uint8_t *p = buf + HEADER_SIZE;
    for (uint16_t i = 0; i < history->count; i++) {
        const slate_history_entry_t *e = &history->entries[slot(history, i)];
        p[0] = e->player;
        p[1] = e->kind;
        p[2] = e->source;
        slate_put_u16(p + 3, (uint16_t)e->delta);
        slate_put_u16(p + 5, (uint16_t)e->total);
        slate_put_u32(p + 7, e->time_s);
        p += ENTRY_SIZE;
    }
    slate_put_u32(p, slate_crc32(buf, size - CRC_SIZE));
    return size;
}

static bool entry_valid(const slate_history_entry_t *e)
{
    if (!args_valid(e->player, (slate_hist_kind_t)e->kind, e->source) || e->delta == 0) {
        return false;
    }
    if (e->kind != SLATE_HIST_COMMANDER && e->source != SLATE_HISTORY_NO_SOURCE) {
        return false;
    }
    switch (e->kind) {
    case SLATE_HIST_LIFE:
        return e->total >= SLATE_LIFE_MIN && e->total <= SLATE_LIFE_MAX;
    case SLATE_HIST_POISON:
        return e->total >= 0 && e->total <= SLATE_POISON_MAX;
    default:
        return e->total >= 0 && e->total <= SLATE_COMMANDER_MAX;
    }
}

slate_state_result_t slate_history_decode(const uint8_t *buf, size_t len,
                                          slate_history_t *history, uint32_t combine_ms)
{
    if (len < HEADER_SIZE + CRC_SIZE) {
        return SLATE_STATE_ERR_SIZE;
    }
    const uint16_t count = slate_get_u16(buf + 5);
    if (len != HEADER_SIZE + ENTRY_SIZE * (size_t)count + CRC_SIZE) {
        return SLATE_STATE_ERR_SIZE;
    }
    if (memcmp(buf, MAGIC, sizeof(MAGIC)) != 0) {
        return SLATE_STATE_ERR_MAGIC;
    }
    if (buf[4] != HISTORY_VERSION) {
        return SLATE_STATE_ERR_VERSION;
    }
    if (slate_get_u32(buf + len - CRC_SIZE) != slate_crc32(buf, len - CRC_SIZE)) {
        return SLATE_STATE_ERR_CRC;
    }
    if (count > SLATE_HISTORY_CAPACITY) {
        return SLATE_STATE_ERR_INVALID;
    }

    slate_history_t decoded;
    slate_history_init(&decoded, combine_ms);
    const uint8_t *p = buf + HEADER_SIZE;
    for (uint16_t i = 0; i < count; i++) {
        slate_history_entry_t *e = &decoded.entries[i];
        e->player = p[0];
        e->kind = p[1];
        e->source = p[2];
        e->delta = (int16_t)slate_get_u16(p + 3);
        e->total = (int16_t)slate_get_u16(p + 5);
        e->time_s = slate_get_u32(p + 7);
        if (!entry_valid(e)) {
            return SLATE_STATE_ERR_INVALID;
        }
        p += ENTRY_SIZE;
    }
    decoded.count = count;
    *history = decoded;
    return SLATE_STATE_OK;
}
