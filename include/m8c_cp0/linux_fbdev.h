#ifndef M8C_CP0_LINUX_FBDEV_H
#define M8C_CP0_LINUX_FBDEV_H

#include <linux/fb.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "m8c_cp0/display_sink.h"

typedef struct m8c_cp0_linux_fbdev {
  int fd;
  uint8_t *mapping;
  size_t mapping_size;
  struct fb_var_screeninfo variable;
  struct fb_fix_screeninfo fixed;
  char path[128];
  bool opened;
} m8c_cp0_linux_fbdev;

void m8c_cp0_linux_fbdev_init(m8c_cp0_linux_fbdev *framebuffer);
bool m8c_cp0_linux_fbdev_start(
    m8c_cp0_linux_fbdev *framebuffer,
    const char *path);
bool m8c_cp0_linux_fbdev_require_size(
    const m8c_cp0_linux_fbdev *framebuffer,
    unsigned width,
    unsigned height);
bool m8c_cp0_linux_fbdev_wait_for_vsync(
    const m8c_cp0_linux_fbdev *framebuffer);
bool m8c_cp0_linux_fbdev_present_rect(
    void *context,
    m8c_cp0_rect rect,
    const uint16_t *pixels,
    size_t stride);
void m8c_cp0_linux_fbdev_sink(
    m8c_cp0_linux_fbdev *framebuffer,
    m8c_cp0_display_sink *sink);
void m8c_cp0_linux_fbdev_stop(m8c_cp0_linux_fbdev *framebuffer);

#endif
