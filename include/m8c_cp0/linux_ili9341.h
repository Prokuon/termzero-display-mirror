#ifndef M8C_CP0_LINUX_ILI9341_H
#define M8C_CP0_LINUX_ILI9341_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "m8c_cp0/display_sink.h"
#include "m8c_cp0/ili9341.h"
#include "m8c_cp0/sysfs_gpio.h"

typedef struct m8c_cp0_linux_ili9341_config {
  char spidev_path[128];
  char gpio_root[128];
  uint32_t spi_speed_hz;
  unsigned dc_gpio;
  unsigned rst_gpio;
  int backlight_gpio;
  bool dc_active_high;
  bool rst_active_high;
  bool backlight_active_high;
  uint8_t madctl;
  bool inverted;
} m8c_cp0_linux_ili9341_config;

typedef struct m8c_cp0_linux_ili9341 {
  m8c_cp0_linux_ili9341_config config;
  m8c_cp0_ili9341 display;
  m8c_cp0_sysfs_gpio dc;
  m8c_cp0_sysfs_gpio rst;
  m8c_cp0_sysfs_gpio backlight;
  int spi_fd;
  bool opened;
} m8c_cp0_linux_ili9341;

void m8c_cp0_linux_ili9341_config_default(
    m8c_cp0_linux_ili9341_config *config);
bool m8c_cp0_linux_ili9341_start(
    m8c_cp0_linux_ili9341 *display,
    const m8c_cp0_linux_ili9341_config *config);
bool m8c_cp0_linux_ili9341_present_rect(
    void *context,
    m8c_cp0_rect rect,
    const uint16_t *pixels,
    size_t stride);
void m8c_cp0_linux_ili9341_stop(m8c_cp0_linux_ili9341 *display);
void m8c_cp0_linux_ili9341_sink(
    m8c_cp0_linux_ili9341 *display,
    m8c_cp0_display_sink *sink);

#endif
