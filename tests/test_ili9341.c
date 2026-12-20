#include <assert.h>
#include <string.h>

#include "m8c_cp0/ili9341.h"

int main(void) {
  m8c_cp0_ili9341_mock mock;
  m8c_cp0_ili9341_transport transport;
  m8c_cp0_ili9341_mock_init(&mock, &transport);

  m8c_cp0_ili9341 display;
  m8c_cp0_ili9341_init(
      &display, transport, (m8c_cp0_ili9341_config){0});

  const uint16_t pixels[] = {
      0x1122, 0x3344, 0x5566, 0x7788,
      0x99AA, 0xBBCC, 0xDDEE, 0xF001,
  };
  const m8c_cp0_rect rect = {
      .x = 1,
      .y = 2,
      .w = 3,
      .h = 2,
  };

  assert(m8c_cp0_ili9341_write_rect(
      &display, rect, pixels, 4));
  assert(m8c_cp0_ili9341_mock_count_command(&mock, 0x2A) == 1);
  assert(m8c_cp0_ili9341_mock_count_command(&mock, 0x2B) == 1);
  assert(m8c_cp0_ili9341_mock_count_command(&mock, 0x2C) == 1);

  const uint8_t expected[] = {
      0x11, 0x22, 0x33, 0x44, 0x55, 0x66,
      0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE,
  };
  assert(mock.length >= sizeof(expected));
  assert(memcmp(
             mock.bytes + mock.length - sizeof(expected),
             expected, sizeof(expected)) == 0);
  assert(!mock.overflow);
  return 0;
}
