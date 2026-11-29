#ifndef M8C_CP0_RECT_H
#define M8C_CP0_RECT_H

#include <stdbool.h>
#include <stdint.h>

#define M8C_CP0_DISPLAY_WIDTH 320u
#define M8C_CP0_DISPLAY_HEIGHT 240u
#define M8C_CP0_INTERNAL_WIDTH 320u
#define M8C_CP0_INTERNAL_HEIGHT 170u

typedef struct m8c_cp0_rect {
  uint16_t x;
  uint16_t y;
  uint16_t w;
  uint16_t h;
} m8c_cp0_rect;

static inline bool m8c_cp0_rect_valid(m8c_cp0_rect rect) {
  return rect.w > 0 && rect.h > 0;
}

static inline uint32_t m8c_cp0_rect_right(m8c_cp0_rect rect) {
  return (uint32_t)rect.x + rect.w;
}

static inline uint32_t m8c_cp0_rect_bottom(m8c_cp0_rect rect) {
  return (uint32_t)rect.y + rect.h;
}

static inline bool m8c_cp0_rect_equals(m8c_cp0_rect a, m8c_cp0_rect b) {
  return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}

static inline bool m8c_cp0_rect_overlaps_or_touches(m8c_cp0_rect a, m8c_cp0_rect b) {
  return a.x <= m8c_cp0_rect_right(b) &&
         b.x <= m8c_cp0_rect_right(a) &&
         a.y <= m8c_cp0_rect_bottom(b) &&
         b.y <= m8c_cp0_rect_bottom(a);
}

static inline m8c_cp0_rect m8c_cp0_rect_union(m8c_cp0_rect a, m8c_cp0_rect b) {
  const uint16_t x = a.x < b.x ? a.x : b.x;
  const uint16_t y = a.y < b.y ? a.y : b.y;
  const uint32_t right =
      m8c_cp0_rect_right(a) > m8c_cp0_rect_right(b)
          ? m8c_cp0_rect_right(a)
          : m8c_cp0_rect_right(b);
  const uint32_t bottom =
      m8c_cp0_rect_bottom(a) > m8c_cp0_rect_bottom(b)
          ? m8c_cp0_rect_bottom(a)
          : m8c_cp0_rect_bottom(b);
  return (m8c_cp0_rect){
      .x = x,
      .y = y,
      .w = (uint16_t)(right - x),
      .h = (uint16_t)(bottom - y),
  };
}

#endif

