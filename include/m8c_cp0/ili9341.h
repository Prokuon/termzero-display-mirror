#ifndef M8C_CP0_ILI9341_H
#define M8C_CP0_ILI9341_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "m8c_cp0/rect.h"

#define M8C_CP0_ILI9341_DEFAULT_MADCTL 0xA8u
#define M8C_CP0_ILI9341_MOCK_CAPACITY 32768u

typedef struct m8c_cp0_ili9341_transport {
  void *context;
  bool (*write_command)(void *context, uint8_t command);
  bool (*write_data)(void *context, const uint8_t *data, size_t length);
  void (*hardware_reset)(void *context);
  void (*delay_ms)(void *context, uint32_t delay_ms);
  void (*set_backlight)(void *context, bool enabled);
} m8c_cp0_ili9341_transport;

typedef struct m8c_cp0_ili9341_config {
  uint8_t madctl;
  bool inverted;
} m8c_cp0_ili9341_config;

typedef struct m8c_cp0_ili9341 {
  m8c_cp0_ili9341_transport transport;
  m8c_cp0_ili9341_config config;
} m8c_cp0_ili9341;

typedef struct m8c_cp0_ili9341_mock {
  uint8_t bytes[M8C_CP0_ILI9341_MOCK_CAPACITY];
  uint8_t dc[M8C_CP0_ILI9341_MOCK_CAPACITY];
  size_t length;
  unsigned reset_count;
  uint32_t total_delay_ms;
  bool backlight_enabled;
  bool overflow;
} m8c_cp0_ili9341_mock;

void m8c_cp0_ili9341_mock_init(
    m8c_cp0_ili9341_mock *mock,
    m8c_cp0_ili9341_transport *transport);
void m8c_cp0_ili9341_mock_clear(m8c_cp0_ili9341_mock *mock);
size_t m8c_cp0_ili9341_mock_count_command(
    const m8c_cp0_ili9341_mock *mock,
    uint8_t command);

void m8c_cp0_ili9341_init(
    m8c_cp0_ili9341 *display,
    m8c_cp0_ili9341_transport transport,
    m8c_cp0_ili9341_config config);
bool m8c_cp0_ili9341_start(m8c_cp0_ili9341 *display);
bool m8c_cp0_ili9341_set_window(
    m8c_cp0_ili9341 *display,
    m8c_cp0_rect rect);
bool m8c_cp0_ili9341_write_pixels(
    m8c_cp0_ili9341 *display,
    const uint16_t *pixels,
    size_t pixel_count);
bool m8c_cp0_ili9341_write_rect(
    m8c_cp0_ili9341 *display,
    m8c_cp0_rect rect,
    const uint16_t *pixels,
    size_t stride);
void m8c_cp0_ili9341_stop(m8c_cp0_ili9341 *display);

#endif
