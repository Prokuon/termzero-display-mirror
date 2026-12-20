#include "m8c_cp0/ili9341.h"

#include <string.h>

enum {
  CMD_SWRESET = 0x01,
  CMD_SLPOUT = 0x11,
  CMD_INVOFF = 0x20,
  CMD_INVON = 0x21,
  CMD_DISPOFF = 0x28,
  CMD_DISPON = 0x29,
  CMD_CASET = 0x2A,
  CMD_RASET = 0x2B,
  CMD_RAMWR = 0x2C,
  CMD_MADCTL = 0x36,
  CMD_COLMOD = 0x3A,
};

typedef struct init_command {
  uint8_t command;
  const uint8_t *data;
  size_t length;
  uint32_t delay_ms;
} init_command;

static bool send_command(
    m8c_cp0_ili9341 *display,
    uint8_t command) {
  return display != NULL && display->transport.write_command != NULL &&
         display->transport.write_command(display->transport.context, command);
}

static bool send_data(
    m8c_cp0_ili9341 *display,
    const uint8_t *data,
    size_t length) {
  if (display == NULL || data == NULL || length == 0 ||
      display->transport.write_data == NULL) {
    return false;
  }
  return display->transport.write_data(
      display->transport.context, data, length);
}

static bool send_init_command(
    m8c_cp0_ili9341 *display,
    init_command command) {
  if (!send_command(display, command.command)) {
    return false;
  }
  if (command.length > 0 && !send_data(display, command.data, command.length)) {
    return false;
  }
  if (command.delay_ms > 0 && display->transport.delay_ms != NULL) {
    display->transport.delay_ms(
        display->transport.context, command.delay_ms);
  }
  return true;
}

static void delay_ms(m8c_cp0_ili9341 *display, uint32_t value) {
  if (display != NULL && display->transport.delay_ms != NULL) {
    display->transport.delay_ms(display->transport.context, value);
  }
}

void m8c_cp0_ili9341_init(
    m8c_cp0_ili9341 *display,
    m8c_cp0_ili9341_transport transport,
    m8c_cp0_ili9341_config config) {
  if (display == NULL) {
    return;
  }
  display->transport = transport;
  display->config = config;
  if (display->config.madctl == 0) {
    display->config.madctl = M8C_CP0_ILI9341_DEFAULT_MADCTL;
  }
}

bool m8c_cp0_ili9341_start(m8c_cp0_ili9341 *display) {
  if (display == NULL || display->transport.write_command == NULL ||
      display->transport.write_data == NULL) {
    return false;
  }

  if (display->transport.hardware_reset != NULL) {
    display->transport.hardware_reset(display->transport.context);
  }
  delay_ms(display, 120);

  static const uint8_t ef[] = {0x03, 0x80, 0x02};
  static const uint8_t cf[] = {0x00, 0xC1, 0x30};
  static const uint8_t ed[] = {0x64, 0x03, 0x12, 0x81};
  static const uint8_t e8[] = {0x85, 0x00, 0x78};
  static const uint8_t cb[] = {0x39, 0x2C, 0x00, 0x34, 0x02};
  static const uint8_t f7[] = {0x20};
  static const uint8_t ea[] = {0x00, 0x00};
  static const uint8_t power1[] = {0x23};
  static const uint8_t power2[] = {0x10};
  static const uint8_t vcom1[] = {0x3E, 0x28};
  static const uint8_t vcom2[] = {0x86};
  static const uint8_t frame_rate[] = {0x00, 0x13};
  static const uint8_t gamma_disable[] = {0x00};
  static const uint8_t gamma_curve[] = {0x01};
  static const uint8_t gamma_pos[] = {
      0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08, 0x4E, 0xF1,
      0x37, 0x07, 0x10, 0x03, 0x0E, 0x09, 0x00};
  static const uint8_t gamma_neg[] = {
      0x00, 0x0E, 0x14, 0x03, 0x11, 0x07, 0x31, 0xC1,
      0x48, 0x08, 0x0F, 0x0C, 0x31, 0x36, 0x0F};
  static const uint8_t display_function[] = {0x08, 0xC2, 0x27};
  static const uint8_t pixel_format[] = {0x55};
  static const uint8_t madctl[] = {0};

  const init_command commands[] = {
      {CMD_SWRESET, NULL, 0, 120},
      {0xEF, ef, sizeof(ef), 0},
      {0xCF, cf, sizeof(cf), 0},
      {0xED, ed, sizeof(ed), 0},
      {0xE8, e8, sizeof(e8), 0},
      {0xCB, cb, sizeof(cb), 0},
      {0xF7, f7, sizeof(f7), 0},
      {0xEA, ea, sizeof(ea), 0},
      {0xC0, power1, sizeof(power1), 0},
      {0xC1, power2, sizeof(power2), 0},
      {0xC5, vcom1, sizeof(vcom1), 0},
      {0xC7, vcom2, sizeof(vcom2), 0},
      {0xB1, frame_rate, sizeof(frame_rate), 0},
      {0xF2, gamma_disable, sizeof(gamma_disable), 0},
      {0x26, gamma_curve, sizeof(gamma_curve), 0},
      {0xE0, gamma_pos, sizeof(gamma_pos), 0},
      {0xE1, gamma_neg, sizeof(gamma_neg), 0},
      {0xB6, display_function, sizeof(display_function), 0},
      {CMD_COLMOD, pixel_format, sizeof(pixel_format), 0},
      {CMD_MADCTL, madctl, 0, 0},
      {CMD_SLPOUT, NULL, 0, 120},
      {CMD_DISPON, NULL, 0, 100},
  };

  for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); ++i) {
    if (commands[i].command == CMD_MADCTL) {
      if (!send_command(display, CMD_MADCTL) ||
          !send_data(display, &display->config.madctl, 1)) {
        return false;
      }
      continue;
    }
    if (!send_init_command(display, commands[i])) {
      return false;
    }
  }

  if (!send_command(
          display,
          display->config.inverted ? CMD_INVON : CMD_INVOFF)) {
    return false;
  }
  if (display->transport.set_backlight != NULL) {
    display->transport.set_backlight(display->transport.context, true);
  }
  return true;
}

bool m8c_cp0_ili9341_set_window(
    m8c_cp0_ili9341 *display,
    m8c_cp0_rect rect) {
  if (display == NULL || !m8c_cp0_rect_valid(rect) ||
      m8c_cp0_rect_right(rect) > M8C_CP0_DISPLAY_WIDTH ||
      m8c_cp0_rect_bottom(rect) > M8C_CP0_DISPLAY_HEIGHT) {
    return false;
  }

  const uint16_t x0 = rect.x;
  const uint16_t x1 = (uint16_t)(rect.x + rect.w - 1);
  const uint16_t y0 = rect.y;
  const uint16_t y1 = (uint16_t)(rect.y + rect.h - 1);
  const uint8_t columns[] = {
      (uint8_t)(x0 >> 8), (uint8_t)x0,
      (uint8_t)(x1 >> 8), (uint8_t)x1,
  };
  const uint8_t rows[] = {
      (uint8_t)(y0 >> 8), (uint8_t)y0,
      (uint8_t)(y1 >> 8), (uint8_t)y1,
  };

  return send_command(display, CMD_CASET) &&
         send_data(display, columns, sizeof(columns)) &&
         send_command(display, CMD_RASET) &&
         send_data(display, rows, sizeof(rows)) &&
         send_command(display, CMD_RAMWR);
}

bool m8c_cp0_ili9341_write_pixels(
    m8c_cp0_ili9341 *display,
    const uint16_t *pixels,
    size_t pixel_count) {
  if (display == NULL || pixels == NULL || pixel_count == 0) {
    return false;
  }

  uint8_t buffer[4096];
  size_t index = 0;
  while (index < pixel_count) {
    const size_t chunk_pixels =
        pixel_count - index < sizeof(buffer) / 2
            ? pixel_count - index
            : sizeof(buffer) / 2;
    for (size_t i = 0; i < chunk_pixels; ++i) {
      const uint16_t color = pixels[index + i];
      buffer[i * 2] = (uint8_t)(color >> 8);
      buffer[i * 2 + 1] = (uint8_t)color;
    }
    if (!send_data(display, buffer, chunk_pixels * 2)) {
      return false;
    }
    index += chunk_pixels;
  }
  return true;
}

bool m8c_cp0_ili9341_write_rect(
    m8c_cp0_ili9341 *display,
    m8c_cp0_rect rect,
    const uint16_t *pixels,
    size_t stride) {
  if (display == NULL || pixels == NULL || stride < rect.w ||
      !m8c_cp0_ili9341_set_window(display, rect)) {
    return false;
  }

  if (stride == rect.w) {
    return m8c_cp0_ili9341_write_pixels(
        display, pixels, (size_t)rect.w * rect.h);
  }

  uint8_t buffer[4096];
  size_t used = 0;
  for (uint16_t y = 0; y < rect.h; ++y) {
    const uint16_t *row = pixels + (size_t)y * stride;
    for (uint16_t x = 0; x < rect.w; ++x) {
      if (used + 2 > sizeof(buffer)) {
        if (!send_data(display, buffer, used)) {
          return false;
        }
        used = 0;
      }
      buffer[used++] = (uint8_t)(row[x] >> 8);
      buffer[used++] = (uint8_t)row[x];
    }
  }
  if (used > 0) {
    if (!send_data(display, buffer, used)) {
      return false;
    }
  }
  return true;
}

void m8c_cp0_ili9341_stop(m8c_cp0_ili9341 *display) {
  if (display == NULL) {
    return;
  }
  if (display->transport.set_backlight != NULL) {
    display->transport.set_backlight(display->transport.context, false);
  }
  (void)send_command(display, CMD_DISPOFF);
}

static bool mock_write(
    m8c_cp0_ili9341_mock *mock,
    uint8_t dc,
    const uint8_t *data,
    size_t length) {
  if (mock == NULL || data == NULL || length == 0) {
    return false;
  }
  if (length > sizeof(mock->bytes) - mock->length) {
    mock->overflow = true;
    return false;
  }
  memcpy(mock->bytes + mock->length, data, length);
  memset(mock->dc + mock->length, dc, length);
  mock->length += length;
  return true;
}

static bool mock_write_command(void *context, uint8_t command) {
  return mock_write(
      (m8c_cp0_ili9341_mock *)context, 0, &command, 1);
}

static bool mock_write_data(
    void *context,
    const uint8_t *data,
    size_t length) {
  return mock_write((m8c_cp0_ili9341_mock *)context, 1, data, length);
}

static void mock_reset(void *context) {
  m8c_cp0_ili9341_mock *mock = (m8c_cp0_ili9341_mock *)context;
  if (mock != NULL) {
    mock->reset_count++;
  }
}

static void mock_delay(void *context, uint32_t delay_ms) {
  m8c_cp0_ili9341_mock *mock = (m8c_cp0_ili9341_mock *)context;
  if (mock != NULL) {
    mock->total_delay_ms += delay_ms;
  }
}

static void mock_backlight(void *context, bool enabled) {
  m8c_cp0_ili9341_mock *mock = (m8c_cp0_ili9341_mock *)context;
  if (mock != NULL) {
    mock->backlight_enabled = enabled;
  }
}

void m8c_cp0_ili9341_mock_init(
    m8c_cp0_ili9341_mock *mock,
    m8c_cp0_ili9341_transport *transport) {
  if (mock == NULL || transport == NULL) {
    return;
  }
  m8c_cp0_ili9341_mock_clear(mock);
  transport->context = mock;
  transport->write_command = mock_write_command;
  transport->write_data = mock_write_data;
  transport->hardware_reset = mock_reset;
  transport->delay_ms = mock_delay;
  transport->set_backlight = mock_backlight;
}

void m8c_cp0_ili9341_mock_clear(m8c_cp0_ili9341_mock *mock) {
  if (mock == NULL) {
    return;
  }
  *mock = (m8c_cp0_ili9341_mock){0};
}

size_t m8c_cp0_ili9341_mock_count_command(
    const m8c_cp0_ili9341_mock *mock,
    uint8_t command) {
  size_t count = 0;
  if (mock == NULL) {
    return 0;
  }
  for (size_t i = 0; i < mock->length; ++i) {
    if (mock->dc[i] == 0 && mock->bytes[i] == command) {
      count++;
    }
  }
  return count;
}
