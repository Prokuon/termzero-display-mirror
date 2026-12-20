#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "termzero_display_mirror/diff.h"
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
      "  --spi-hz N       external display SPI clock, default 40000000\n"
      "  --full-frame-fps N  large-update rate limit, default 12\n"
      "  --large-area N   large-update threshold percent, default 30\n"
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

static uint32_t parse_spi_hz(const char *program, const char *text) {
  char *end = NULL;
  errno = 0;
  const unsigned long value = strtoul(text, &end, 0);
  if (errno != 0 || end == text || *end != '\0' ||
      value < 1000000ul || value > 80000000ul) {
    fprintf(stderr, "%s: invalid SPI frequency: %s\n", program, text);
    exit(2);
  }
  return (uint32_t)value;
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

static bool read_framebuffer_pair(
    const m8c_cp0_linux_fbdev *framebuffer,
    uint16_t *current,
    uint16_t *verification) {
  (void)m8c_cp0_linux_fbdev_wait_for_vsync(framebuffer);
  return read_framebuffer(framebuffer, current) &&
         read_framebuffer(framebuffer, verification);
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

static bool is_large_update(
    m8c_cp0_rect rect,
    size_t frame_pixel_count,
    unsigned threshold_percent) {
  const uint64_t changed_pixels =
      (uint64_t)rect.w * (uint64_t)rect.h;
  return changed_pixels * 100u >=
         (uint64_t)frame_pixel_count * threshold_percent;
}

int main(int argc, char **argv) {
  const char *program = argv[0];
  unsigned fps = 10;
  unsigned full_frame_fps = 12;
  unsigned large_area_percent = 30;
  uint32_t spi_hz = 40000000;
  unsigned full_period_seconds = 10;
  bool enable_hat_power = true;

  for (int index = 1; index < argc; ++index) {
    if (strcmp(argv[index], "--fps") == 0 && index + 1 < argc) {
      fps = parse_unsigned(program, argv[++index]);
    } else if (strcmp(argv[index], "--spi-hz") == 0 &&
               index + 1 < argc) {
      spi_hz = parse_spi_hz(program, argv[++index]);
    } else if (strcmp(argv[index], "--full-frame-fps") == 0 &&
               index + 1 < argc) {
      full_frame_fps = parse_unsigned(program, argv[++index]);
    } else if (strcmp(argv[index], "--large-area") == 0 &&
               index + 1 < argc) {
      large_area_percent = parse_unsigned(program, argv[++index]);
      if (large_area_percent > 100) {
        fprintf(
            stderr,
            "%s: invalid large-area percent: %u\n",
            program,
            large_area_percent);
        return 2;
      }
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
  display_config.spi_speed_hz = spi_hz;
  m8c_cp0_linux_ili9341 display;
  if (!m8c_cp0_linux_ili9341_start(&display, &display_config)) {
    fprintf(stderr, "%s: failed to initialize external ILI9341\n", program);
    m8c_cp0_linux_fbdev_stop(&framebuffer);
    return 1;
  }

  const size_t pixel_count =
      (size_t)INTERNAL_WIDTH * INTERNAL_HEIGHT;
  uint16_t *current = calloc(pixel_count, sizeof(*current));
  uint16_t *verification = calloc(pixel_count, sizeof(*verification));
  uint16_t *previous = calloc(pixel_count, sizeof(*previous));
  uint16_t *black = calloc(
      (size_t)EXTERNAL_WIDTH * EXTERNAL_HEIGHT, sizeof(*black));
  if (current == NULL || verification == NULL ||
      previous == NULL || black == NULL) {
    fprintf(stderr, "%s: frame allocation failed\n", program);
    free(current);
    free(verification);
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
  const double full_frame_interval =
      1.0 / (double)full_frame_fps;
  double next_full_refresh = 0.0;
  double last_large_present = 0.0;
  while (!stop_requested) {
    const double started = monotonic_seconds();
    if (!read_framebuffer_pair(&framebuffer, current, verification)) {
      fprintf(stderr, "%s: framebuffer read failed\n", program);
      break;
    }
    if (memcmp(
            current, verification,
            pixel_count * sizeof(*current)) != 0) {
      const double elapsed = monotonic_seconds() - started;
      if (elapsed < frame_interval) {
        usleep(
            (useconds_t)((frame_interval - elapsed) * 1000000.0));
      }
      continue;
    }

    m8c_cp0_rect changed;
    bool changed_found = termzero_display_changed_rect(
        current, previous, INTERNAL_WIDTH, INTERNAL_HEIGHT, &changed);
    const bool periodic_full_refresh = started >= next_full_refresh;
    if (periodic_full_refresh) {
      changed = (m8c_cp0_rect){
          0, 0, INTERNAL_WIDTH, INTERNAL_HEIGHT};
      changed_found = true;
    }
    const bool large_update =
        changed_found &&
        is_large_update(
            changed, pixel_count, large_area_percent);
    const bool throttle_large_update =
        large_update &&
        started - last_large_present < full_frame_interval;
    if (changed_found && !throttle_large_update) {
      if (!present_region(&display, current, changed)) {
        fprintf(stderr, "%s: external display update failed\n", program);
        break;
      }
      const double presented = monotonic_seconds();
      if (large_update) {
        last_large_present = presented;
      }
      if (periodic_full_refresh) {
        next_full_refresh =
            presented + (double)full_period_seconds;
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
  free(verification);
  free(current);
  m8c_cp0_linux_ili9341_stop(&display);
  m8c_cp0_linux_fbdev_stop(&framebuffer);
  return 0;
}
