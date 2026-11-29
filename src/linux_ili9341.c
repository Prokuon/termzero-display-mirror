#include "m8c_cp0/linux_ili9341.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/spi/spidev.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static bool spi_write(
    m8c_cp0_linux_ili9341 *display,
    const uint8_t *data,
    size_t length) {
  if (display == NULL || display->spi_fd < 0 || data == NULL || length == 0) {
    return false;
  }
  while (length > 0) {
    const size_t chunk = length > 4096 ? 4096 : length;
    struct spi_ioc_transfer transfer;
    memset(&transfer, 0, sizeof(transfer));
    transfer.tx_buf = (unsigned long)data;
    transfer.len = (uint32_t)chunk;
    transfer.speed_hz = display->config.spi_speed_hz;
    transfer.bits_per_word = 8;
    if (ioctl(display->spi_fd, SPI_IOC_MESSAGE(1), &transfer) < 0) {
      return false;
    }
    data += chunk;
    length -= chunk;
  }
  return true;
}

static bool transport_command(void *context, uint8_t command) {
  m8c_cp0_linux_ili9341 *display = (m8c_cp0_linux_ili9341 *)context;
  return m8c_cp0_sysfs_gpio_set(&display->dc, false) &&
         spi_write(display, &command, 1);
}

static bool transport_data(
    void *context,
    const uint8_t *data,
    size_t length) {
  m8c_cp0_linux_ili9341 *display = (m8c_cp0_linux_ili9341 *)context;
  return m8c_cp0_sysfs_gpio_set(&display->dc, true) &&
         spi_write(display, data, length);
}

static void transport_reset(void *context) {
  m8c_cp0_linux_ili9341 *display = (m8c_cp0_linux_ili9341 *)context;
  (void)m8c_cp0_sysfs_gpio_set(&display->rst, true);
  usleep(20 * 1000);
  (void)m8c_cp0_sysfs_gpio_set(&display->rst, false);
  usleep(120 * 1000);
}

static void transport_delay(void *context, uint32_t delay_ms) {
  (void)context;
  usleep(delay_ms * 1000u);
}

static void transport_backlight(void *context, bool enabled) {
  m8c_cp0_linux_ili9341 *display = (m8c_cp0_linux_ili9341 *)context;
  if (display->config.backlight_gpio >= 0) {
    (void)m8c_cp0_sysfs_gpio_set(&display->backlight, enabled);
  }
}

void m8c_cp0_linux_ili9341_config_default(
    m8c_cp0_linux_ili9341_config *config) {
  if (config == NULL) {
    return;
  }
  memset(config, 0, sizeof(*config));
  strcpy(config->spidev_path, "/dev/spidev0.1");
  strcpy(config->gpio_root, "/dev/gpiochip0");
  config->spi_speed_hz = 20000000;
  config->dc_gpio = 22;
  config->rst_gpio = 14;
  config->backlight_gpio = 15;
  config->dc_active_high = true;
  config->rst_active_high = false;
  config->backlight_active_high = true;
  config->madctl = M8C_CP0_ILI9341_DEFAULT_MADCTL;
  config->inverted = false;
}

bool m8c_cp0_linux_ili9341_start(
    m8c_cp0_linux_ili9341 *display,
    const m8c_cp0_linux_ili9341_config *config) {
  if (display == NULL || config == NULL) {
    return false;
  }
  memset(display, 0, sizeof(*display));
  display->spi_fd = -1;
  m8c_cp0_sysfs_gpio_init(&display->dc);
  m8c_cp0_sysfs_gpio_init(&display->rst);
  m8c_cp0_sysfs_gpio_init(&display->backlight);
  display->config = *config;

  display->spi_fd = open(config->spidev_path, O_RDWR | O_CLOEXEC);
  if (display->spi_fd < 0) {
    return false;
  }
  uint8_t mode = SPI_MODE_0;
  uint8_t bits = 8;
  if (ioctl(display->spi_fd, SPI_IOC_WR_MODE, &mode) < 0 ||
      ioctl(display->spi_fd, SPI_IOC_WR_BITS_PER_WORD, &bits) < 0 ||
      ioctl(display->spi_fd, SPI_IOC_WR_MAX_SPEED_HZ,
            &config->spi_speed_hz) < 0) {
    close(display->spi_fd);
    display->spi_fd = -1;
    return false;
  }

  if (!m8c_cp0_sysfs_gpio_open_output(
          &display->dc,
          config->gpio_root,
          config->dc_gpio,
          config->dc_active_high,
          false) ||
      !m8c_cp0_sysfs_gpio_open_output(
          &display->rst,
          config->gpio_root,
          config->rst_gpio,
          config->rst_active_high,
          true)) {
    m8c_cp0_linux_ili9341_stop(display);
    return false;
  }
  if (config->backlight_gpio >= 0 &&
      !m8c_cp0_sysfs_gpio_open_output(
          &display->backlight,
          config->gpio_root,
          (unsigned)config->backlight_gpio,
          config->backlight_active_high,
          false)) {
    m8c_cp0_linux_ili9341_stop(display);
    return false;
  }

  const m8c_cp0_ili9341_transport transport = {
      .context = display,
      .write_command = transport_command,
      .write_data = transport_data,
      .hardware_reset = transport_reset,
      .delay_ms = transport_delay,
      .set_backlight = transport_backlight,
  };
  m8c_cp0_ili9341_init(
      &display->display,
      transport,
      (m8c_cp0_ili9341_config){
          .madctl = config->madctl,
          .inverted = config->inverted,
      });
  display->opened = true;
  if (!m8c_cp0_ili9341_start(&display->display)) {
    m8c_cp0_linux_ili9341_stop(display);
    return false;
  }
  return true;
}

bool m8c_cp0_linux_ili9341_present_rect(
    void *context,
    m8c_cp0_rect rect,
    const uint16_t *pixels,
    size_t stride) {
  m8c_cp0_linux_ili9341 *display = (m8c_cp0_linux_ili9341 *)context;
  return display != NULL && display->opened &&
         m8c_cp0_ili9341_write_rect(&display->display, rect, pixels, stride);
}

void m8c_cp0_linux_ili9341_stop(m8c_cp0_linux_ili9341 *display) {
  if (display == NULL) {
    return;
  }
  if (display->opened) {
    m8c_cp0_ili9341_stop(&display->display);
  }
  m8c_cp0_sysfs_gpio_close(&display->dc);
  m8c_cp0_sysfs_gpio_close(&display->rst);
  m8c_cp0_sysfs_gpio_close(&display->backlight);
  if (display->spi_fd >= 0) {
    close(display->spi_fd);
  }
  display->spi_fd = -1;
  display->opened = false;
}

void m8c_cp0_linux_ili9341_sink(
    m8c_cp0_linux_ili9341 *display,
    m8c_cp0_display_sink *sink) {
  if (sink == NULL) {
    return;
  }
  sink->context = display;
  sink->present_rect = m8c_cp0_linux_ili9341_present_rect;
  sink->shutdown = NULL;
}
