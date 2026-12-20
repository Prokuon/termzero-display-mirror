#include "m8c_cp0/linux_fbdev.h"

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

void m8c_cp0_linux_fbdev_init(m8c_cp0_linux_fbdev *framebuffer) {
  if (framebuffer != NULL) {
    memset(framebuffer, 0, sizeof(*framebuffer));
    framebuffer->fd = -1;
  }
}

bool m8c_cp0_linux_fbdev_start(
    m8c_cp0_linux_fbdev *framebuffer,
    const char *path) {
  if (framebuffer == NULL || path == NULL || path[0] == '\0' ||
      strlen(path) >= sizeof(framebuffer->path)) {
    return false;
  }
  m8c_cp0_linux_fbdev_stop(framebuffer);
  m8c_cp0_linux_fbdev_init(framebuffer);

  framebuffer->fd = open(path, O_RDWR | O_CLOEXEC);
  if (framebuffer->fd < 0) {
    return false;
  }
  if (ioctl(framebuffer->fd, FBIOGET_VSCREENINFO,
            &framebuffer->variable) < 0 ||
      ioctl(framebuffer->fd, FBIOGET_FSCREENINFO,
            &framebuffer->fixed) < 0) {
    m8c_cp0_linux_fbdev_stop(framebuffer);
    return false;
  }
  if (framebuffer->variable.bits_per_pixel != 16 &&
      framebuffer->variable.bits_per_pixel != 32) {
    m8c_cp0_linux_fbdev_stop(framebuffer);
    return false;
  }

  framebuffer->mapping_size =
      (size_t)framebuffer->fixed.line_length * framebuffer->variable.yres;
  framebuffer->mapping = mmap(
      NULL,
      framebuffer->mapping_size,
      PROT_READ | PROT_WRITE,
      MAP_SHARED,
      framebuffer->fd,
      0);
  if (framebuffer->mapping == MAP_FAILED) {
    framebuffer->mapping = NULL;
    m8c_cp0_linux_fbdev_stop(framebuffer);
    return false;
  }
  strcpy(framebuffer->path, path);
  framebuffer->opened = true;
  return true;
}

bool m8c_cp0_linux_fbdev_require_size(
    const m8c_cp0_linux_fbdev *framebuffer,
    unsigned width,
    unsigned height) {
  return framebuffer != NULL && framebuffer->opened &&
         framebuffer->variable.xres == width &&
         framebuffer->variable.yres == height;
}

bool m8c_cp0_linux_fbdev_wait_for_vsync(
    const m8c_cp0_linux_fbdev *framebuffer) {
  if (framebuffer == NULL || !framebuffer->opened ||
      framebuffer->fd < 0) {
    return false;
  }
  uint32_t crtc = 0;
  return ioctl(framebuffer->fd, FBIO_WAITFORVSYNC, &crtc) == 0;
}

static uint32_t rgb565_to_xrgb8888(uint16_t color) {
  const uint32_t r = (color >> 11) & 0x1Fu;
  const uint32_t g = (color >> 5) & 0x3Fu;
  const uint32_t b = color & 0x1Fu;
  return ((r << 3) | (r >> 2)) << 16 |
         ((g << 2) | (g >> 4)) << 8 |
         ((b << 3) | (b >> 2));
}

bool m8c_cp0_linux_fbdev_present_rect(
    void *context,
    m8c_cp0_rect rect,
    const uint16_t *pixels,
    size_t stride) {
  m8c_cp0_linux_fbdev *framebuffer = (m8c_cp0_linux_fbdev *)context;
  if (framebuffer == NULL || !framebuffer->opened || pixels == NULL ||
      stride < rect.w ||
      m8c_cp0_rect_right(rect) > framebuffer->variable.xres ||
      m8c_cp0_rect_bottom(rect) > framebuffer->variable.yres) {
    return false;
  }

  for (uint16_t y = 0; y < rect.h; ++y) {
    uint8_t *row =
        framebuffer->mapping +
        (size_t)(rect.y + y) * framebuffer->fixed.line_length +
        (size_t)rect.x * (framebuffer->variable.bits_per_pixel / 8);
    const uint16_t *source = pixels + (size_t)y * stride;
    if (framebuffer->variable.bits_per_pixel == 16) {
      memcpy(row, source, (size_t)rect.w * 2);
    } else {
      uint32_t *destination = (uint32_t *)row;
      for (uint16_t x = 0; x < rect.w; ++x) {
        destination[x] = rgb565_to_xrgb8888(source[x]);
      }
    }
  }
  return true;
}

void m8c_cp0_linux_fbdev_sink(
    m8c_cp0_linux_fbdev *framebuffer,
    m8c_cp0_display_sink *sink) {
  if (sink == NULL) {
    return;
  }
  sink->context = framebuffer;
  sink->present_rect = m8c_cp0_linux_fbdev_present_rect;
  sink->shutdown = NULL;
}

void m8c_cp0_linux_fbdev_stop(m8c_cp0_linux_fbdev *framebuffer) {
  if (framebuffer == NULL) {
    return;
  }
  if (framebuffer->mapping != NULL) {
    munmap(framebuffer->mapping, framebuffer->mapping_size);
  }
  if (framebuffer->fd >= 0) {
    close(framebuffer->fd);
  }
  framebuffer->mapping = NULL;
  framebuffer->mapping_size = 0;
  framebuffer->fd = -1;
  framebuffer->opened = false;
}
