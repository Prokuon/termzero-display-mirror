#include <assert.h>
#include <string.h>

#include "cardputer_display_mirror/diff.h"

int main(void) {
  uint16_t previous[16 * 8] = {0};
  uint16_t current[16 * 8] = {0};
  m8c_cp0_rect rect = {0};

  assert(!cardputer_display_changed_rect(
      current, previous, 16, 8, &rect));

  current[3 * 16 + 4] = 0x1234;
  current[4 * 16 + 6] = 0x5678;
  assert(cardputer_display_changed_rect(
      current, previous, 16, 8, &rect));
  assert(rect.x == 4);
  assert(rect.y == 3);
  assert(rect.w == 3);
  assert(rect.h == 2);

  memcpy(previous, current, sizeof(previous));
  assert(!cardputer_display_changed_rect(
      current, previous, 16, 8, &rect));
  return 0;
}
