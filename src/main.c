#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "cardputer_display_mirror/diff.h"
#include "m8c_cp0/linux_fbdev.h"
#include "m8c_cp0/linux_ili9341.h"
#include "m8c_cp0/sysfs_gpio.h"

#define INTERNAL_WIDTH 320u
#define INTERNAL_HEIGHT 170u
#define EXTERNAL_WIDTH 320u
#define EXTERNAL_HEIGHT 240u
#define Y_OFFSET ((EXTERNAL_HEIGHT - INTERNAL_HEIGHT) / 2u)

static volatile sig_atomic_t stop_requested;

static void handle_signal(int signal_number) {
  (void)signal_number;
  stop_requested = 1;
}

static double monotonic_seconds(void) {
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  return (double)now.tv_sec + (double)now.tv_nsec / 1000000000.0;
}

static void usage(const char *program) {
  fprintf(
      stderr,
      "usage: %s [options]\n"
      "  --fps N          maximum polling rate, default 10\n"
      "  --no-hat-power   do not enable EXT 5VOUT\n"
      "  --full-period N  periodic full refresh seconds, default 10\n",
      program);
}

static unsigned parse_unsigned(const char *program, const char *text) {
  char *end = NULL;
  errno = 0;
  const unsigned long value = strtoul(text, &end, 0);
  if (errno != 0 || end == text || *end != '\0' ||
      value == 0 || value > 60) {
    fprintf(stderr, "%s: invalid number: %s\n", program, text);
    exit(2);
  }
  return (unsigned)value;
}

static bool read_framebuffer(
    const m8c_cp0_linux_fbdev *framebuffer,
    uint16_t *pixels) {
  if (framebuffer == NULL || !framebuffer->opened ||
      framebuffer->mapping == NULL || pixels == NULL ||
      framebuffer->variable.bits_per_pixel != 16 ||
      framebuffer->fixed.line_length < INTERNAL_WIDTH * sizeof(uint16_t)) {
    return false;
  }
  for (unsigned y = 0; y < INTERNAL_HEIGHT; ++y) {
    memcpy(
        pixels + (size_t)y * INTERNAL_WIDTH,
        framebuffer->mapping +
            (size_t)y * framebuffer->fixed.line_length,
        INTERNAL_WIDTH * sizeof(uint16_t));
  }
  return true;
}

static bool present_region(
    m8c_cp0_linux_ili9341 *display,
    const uint16_t *frame,
    m8c_cp0_rect source) {
  const int target_y = (int)source.y + (int)Y_OFFSET;
  if (target_y < 0 ||
      (unsigned)target_y + source.h > EXTERNAL_HEIGHT) {
    return false;
  }
  const uint16_t *origin =
      frame + (size_t)source.y * INTERNAL_WIDTH + source.x;
  const m8c_cp0_rect target = {
      .x = source.x,
      .y = (uint16_t)target_y,
      .w = source.w,
      .h = source.h,
  };
  return m8c_cp0_linux_ili9341_present_rect(
      display, target, origin, INTERNAL_WIDTH);
}

int main(int argc, char **argv) {
  const char *program = argv[0];
  unsigned fps = 10;
  unsigned full_period_seconds = 10;
  bool enable_hat_power = true;

  for (int index = 1; index < argc; ++index) {
    if (strcmp(argv[index], "--fps") == 0 && index + 1 < argc) {
      fps = parse_unsigned(program, argv[++index]);
    } else if (strcmp(argv[index], "--full-period") == 0 &&
               index + 1 < argc) {
      full_period_seconds = parse_unsigned(program, argv[++index]);
    } else if (strcmp(argv[index], "--no-hat-power") == 0) {
      enable_hat_power = false;
    } else {
      usage(program);
      return 2;
    }
  }

  signal(SIGINT, handle_signal);
  signal(SIGTERM, handle_signal);

  m8c_cp0_linux_fbdev framebuffer;
  m8c_cp0_linux_fbdev_init(&framebuffer);
  if (!m8c_cp0_linux_fbdev_start(&framebuffer, "/dev/fb0") ||
      !m8c_cp0_linux_fbdev_require_size(
          &framebuffer, INTERNAL_WIDTH, INTERNAL_HEIGHT)) {
    fprintf(stderr, "%s: no compatible 320x170 /dev/fb0\n", program);
    m8c_cp0_linux_fbdev_stop(&framebuffer);
    return 1;
  }
  if (framebuffer.variable.bits_per_pixel != 16) {
    fprintf(stderr, "%s: /dev/fb0 is not 16-bit RGB565\n", program);
    m8c_cp0_linux_fbdev_stop(&framebuffer);
    return 1;
  }

  if (enable_hat_power &&
      !m8c_cp0_hat_power_set(
          "/sys/class/leds/ext_5v_out/brightness", true)) {
    fprintf(stderr, "%s: warning: could not enable EXT 5VOUT\n", program);
  }

  m8c_cp0_linux_ili9341_config display_config;
  m8c_cp0_linux_ili9341_config_default(&display_config);
  m8c_cp0_linux_ili9341 display;
  if (!m8c_cp0_linux_ili9341_start(&display, &display_config)) {
    fprintf(stderr, "%s: failed to initialize external ILI9341\n", program);
    m8c_cp0_linux_fbdev_stop(&framebuffer);
    return 1;
  }

  const size_t pixel_count =
      (size_t)INTERNAL_WIDTH * INTERNAL_HEIGHT;
  uint16_t *current = calloc(pixel_count, sizeof(*current));
  uint16_t *previous = calloc(pixel_count, sizeof(*previous));
  uint16_t *black = calloc(
      (size_t)EXTERNAL_WIDTH * EXTERNAL_HEIGHT, sizeof(*black));
  if (current == NULL || previous == NULL || black == NULL) {
    fprintf(stderr, "%s: frame allocation failed\n", program);
    free(current);
    free(previous);
    free(black);
    m8c_cp0_linux_ili9341_stop(&display);
    m8c_cp0_linux_fbdev_stop(&framebuffer);
    return 1;
  }

  (void)m8c_cp0_linux_ili9341_present_rect(
      &display,
      (m8c_cp0_rect){0, 0, EXTERNAL_WIDTH, EXTERNAL_HEIGHT},
      black,
      EXTERNAL_WIDTH);

  const double frame_interval = 1.0 / (double)fps;
  double next_full_refresh = 0.0;
  while (!stop_requested) {
    const double started = monotonic_seconds();
    if (!read_framebuffer(&framebuffer, current)) {
      fprintf(stderr, "%s: framebuffer read failed\n", program);
      break;
    }

    m8c_cp0_rect changed;
    bool changed_found = cardputer_display_changed_rect(
        current, previous, INTERNAL_WIDTH, INTERNAL_HEIGHT, &changed);
    if (started >= next_full_refresh) {
      changed = (m8c_cp0_rect){
          0, 0, INTERNAL_WIDTH, INTERNAL_HEIGHT};
      changed_found = true;
      next_full_refresh = started + (double)full_period_seconds;
    }
    if (changed_found) {
      if (!present_region(&display, current, changed)) {
        fprintf(stderr, "%s: external display update failed\n", program);
        break;
      }
      memcpy(previous, current, pixel_count * sizeof(*previous));
    }

    const double elapsed = monotonic_seconds() - started;
    if (elapsed < frame_interval) {
      usleep(
          (useconds_t)((frame_interval - elapsed) * 1000000.0));
    }
  }

  (void)m8c_cp0_linux_ili9341_present_rect(
      &display,
      (m8c_cp0_rect){0, 0, EXTERNAL_WIDTH, EXTERNAL_HEIGHT},
      black,
      EXTERNAL_WIDTH);
  free(black);
  free(previous);
  free(current);
  m8c_cp0_linux_ili9341_stop(&display);
  m8c_cp0_linux_fbdev_stop(&framebuffer);
  return 0;
}
