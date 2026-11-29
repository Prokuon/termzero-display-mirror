#include "cardputer_display_mirror/diff.h"

#include <string.h>

bool cardputer_display_changed_rect(
    const uint16_t *current,
    const uint16_t *previous,
    unsigned width,
    unsigned height,
    m8c_cp0_rect *rect) {
  if (current == NULL || previous == NULL || rect == NULL ||
      width == 0 || height == 0 ||
      width > UINT16_MAX || height > UINT16_MAX) {
    return false;
  }

  unsigned min_x = width;
  unsigned min_y = height;
  unsigned max_x = 0;
  unsigned max_y = 0;
  bool changed = false;

  for (unsigned y = 0; y < height; ++y) {
    const uint16_t *current_row = current + (size_t)y * width;
    const uint16_t *previous_row = previous + (size_t)y * width;
    if (memcmp(current_row, previous_row, (size_t)width * sizeof(uint16_t)) == 0) {
      continue;
    }

    unsigned first = 0;
    while (first < width && current_row[first] == previous_row[first]) {
      ++first;
    }
    unsigned last = width;
    while (last > first && current_row[last - 1] == previous_row[last - 1]) {
      --last;
    }

    if (!changed) {
      min_y = y;
      changed = true;
    }
    max_y = y;
    if (first < min_x) {
      min_x = first;
    }
    if (last > max_x) {
      max_x = last;
    }
  }

  if (!changed) {
    return false;
  }
  *rect = (m8c_cp0_rect){
      .x = (uint16_t)min_x,
      .y = (uint16_t)min_y,
      .w = (uint16_t)(max_x - min_x),
      .h = (uint16_t)(max_y - min_y + 1),
  };
  return true;
}
