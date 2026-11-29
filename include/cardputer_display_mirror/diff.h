#ifndef CARDPUTER_DISPLAY_MIRROR_DIFF_H
#define CARDPUTER_DISPLAY_MIRROR_DIFF_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "m8c_cp0/rect.h"

bool cardputer_display_changed_rect(
    const uint16_t *current,
    const uint16_t *previous,
    unsigned width,
    unsigned height,
    m8c_cp0_rect *rect);

#endif
