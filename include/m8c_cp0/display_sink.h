#ifndef M8C_CP0_DISPLAY_SINK_H
#define M8C_CP0_DISPLAY_SINK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "m8c_cp0/rect.h"

typedef bool (*m8c_cp0_present_rect_fn)(
    void *context,
    m8c_cp0_rect rect,
    const uint16_t *pixels,
    size_t stride);
typedef void (*m8c_cp0_display_shutdown_fn)(void *context);

typedef struct m8c_cp0_display_sink {
  void *context;
  m8c_cp0_present_rect_fn present_rect;
  m8c_cp0_display_shutdown_fn shutdown;
} m8c_cp0_display_sink;

#endif

