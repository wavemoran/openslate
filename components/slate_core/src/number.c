#include "slate_number.h"

bool slate_number_rotation_ambiguous(int32_t value)
{
    if (value < 0) {
        return false;
    }
    // Rotating 180 degrees reverses the digits and turns each one around.
    // The original's lowest digit becomes the rotated number's leading one,
    // so a trailing zero (other than in "0" itself) is a leading zero.
    if (value >= 10 && value % 10 == 0) {
        return false;
    }
    uint32_t rest = (uint32_t)value;
    uint64_t rotated = 0;
    do {
        const uint32_t digit = rest % 10u;
        uint32_t turned;
        switch (digit) {
        case 0:
        case 8:
            turned = digit;
            break;
        case 6:
            turned = 9;
            break;
        case 9:
            turned = 6;
            break;
        default:
            return false;
        }
        rotated = rotated * 10u + turned;
        rest /= 10u;
    } while (rest != 0u);
    return rotated != (uint64_t)value;
}

void slate_underline_metrics(int16_t damage_px, int16_t *thick, int16_t *gap)
{
    if (damage_px >= 236) {
        *thick = 7;
        *gap = 4;
    } else if (damage_px >= 200) {
        *thick = 6;
        *gap = 5;
    } else {
        *thick = 4;
        *gap = 4;
    }
}

int16_t slate_underline_width(int16_t text_w)
{
    return (int16_t)(text_w * SLATE_UNDERLINE_WIDTH_PCT / 100);
}

bool slate_underline_place(int16_t ink_bottom, int16_t limit, int16_t thick, int16_t gap, int16_t *top,
                           int16_t *thick_out)
{
    const int16_t room = (int16_t)(limit - ink_bottom);
    if (gap + thick > room && gap > SLATE_UNDERLINE_MIN_GAP) {
        gap = (int16_t)(room - thick > SLATE_UNDERLINE_MIN_GAP ? room - thick : SLATE_UNDERLINE_MIN_GAP);
    }
    if (gap + thick > room && thick > SLATE_UNDERLINE_MIN_THICK) {
        thick = (int16_t)(room - gap > SLATE_UNDERLINE_MIN_THICK ? room - gap : SLATE_UNDERLINE_MIN_THICK);
    }
    *top = (int16_t)(ink_bottom + gap);
    *thick_out = thick;
    return gap + thick <= room;
}
