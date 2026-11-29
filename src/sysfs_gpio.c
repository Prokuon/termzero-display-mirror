#include "m8c_cp0/sysfs_gpio.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/gpio.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

static bool write_all(int fd, const char *data, size_t length) {
  size_t offset = 0;
  while (offset < length) {
    const ssize_t written = write(fd, data + offset, length - offset);
    if (written < 0 && errno == EINTR) {
      continue;
    }
    if (written <= 0) {
      return false;
    }
    offset += (size_t)written;
  }
  return true;
}

static bool write_path(const char *path, const char *value) {
  const int fd = open(path, O_WRONLY | O_CLOEXEC);
  if (fd < 0) {
    return false;
  }
  const bool ok = write_all(fd, value, strlen(value));
  close(fd);
  return ok;
}

static bool make_gpio_path(
    const m8c_cp0_sysfs_gpio *gpio,
    const char *suffix,
    char *out,
    size_t out_size) {
  const int length = snprintf(
      out, out_size, "%s/gpio%u/%s", gpio->root, gpio->gpio, suffix);
  return length > 0 && (size_t)length < out_size;
}

void m8c_cp0_sysfs_gpio_init(m8c_cp0_sysfs_gpio *gpio) {
  if (gpio == NULL) {
    return;
  }
  memset(gpio, 0, sizeof(*gpio));
  gpio->value_fd = -1;
  gpio->active_high = true;
}

static bool open_line_output(
    m8c_cp0_sysfs_gpio *gpio,
    const char *chip_path,
    unsigned gpio_number,
    bool active_high,
    bool initial_value) {
  const int chip_fd = open(chip_path, O_RDWR | O_CLOEXEC);
  if (chip_fd < 0) {
    return false;
  }

  struct gpio_v2_line_request request = {0};
  request.offsets[0] = gpio_number;
  request.num_lines = 1;
  request.config.flags = GPIO_V2_LINE_FLAG_OUTPUT;
  request.config.num_attrs = 1;
  request.config.attrs[0].attr.id =
      GPIO_V2_LINE_ATTR_ID_OUTPUT_VALUES;
  request.config.attrs[0].mask = 1;
  const bool physical_value =
      active_high ? initial_value : !initial_value;
  request.config.attrs[0].attr.values = physical_value ? 1 : 0;
  strncpy(request.consumer, "m8c-cardputerzero",
          sizeof(request.consumer) - 1);

  const bool ok =
      ioctl(chip_fd, GPIO_V2_GET_LINE_IOCTL, &request) == 0;
  close(chip_fd);
  if (!ok) {
    return false;
  }

  gpio->value_fd = request.fd;
  return true;
}

static bool export_if_needed(m8c_cp0_sysfs_gpio *gpio) {
  char value_path[192];
  if (!make_gpio_path(gpio, "value", value_path, sizeof(value_path))) {
    return false;
  }
  if (access(value_path, F_OK) == 0) {
    return true;
  }

  char export_path[160];
  const int length = snprintf(
      export_path, sizeof(export_path), "%s/export", gpio->root);
  if (length <= 0 || (size_t)length >= sizeof(export_path)) {
    return false;
  }
  char number[16];
  snprintf(number, sizeof(number), "%u", gpio->gpio);
  if (!write_path(export_path, number) && errno != EBUSY) {
    return false;
  }

  for (unsigned attempt = 0; attempt < 20; ++attempt) {
    if (access(value_path, F_OK) == 0) {
      return true;
    }
    usleep(5000);
  }
  return false;
}

bool m8c_cp0_sysfs_gpio_open_output(
    m8c_cp0_sysfs_gpio *gpio,
    const char *root,
    unsigned gpio_number,
    bool active_high,
    bool initial_value) {
  if (gpio == NULL || root == NULL) {
    return false;
  }
  m8c_cp0_sysfs_gpio_close(gpio);
  m8c_cp0_sysfs_gpio_init(gpio);
  if (strlen(root) >= sizeof(gpio->root)) {
    return false;
  }
  strcpy(gpio->root, root);
  gpio->gpio = gpio_number;
  gpio->active_high = active_high;

  if (strncmp(root, "/dev/gpiochip", strlen("/dev/gpiochip")) == 0) {
    if (!open_line_output(
            gpio, root, gpio_number, active_high, initial_value)) {
      m8c_cp0_sysfs_gpio_close(gpio);
      return false;
    }
    return true;
  }

  if (!export_if_needed(gpio)) {
    m8c_cp0_sysfs_gpio_close(gpio);
    return false;
  }

  char direction_path[192];
  if (!make_gpio_path(gpio, "direction", direction_path, sizeof(direction_path)) ||
      !write_path(direction_path, "out")) {
    m8c_cp0_sysfs_gpio_close(gpio);
    return false;
  }

  if (!make_gpio_path(gpio, "value", direction_path, sizeof(direction_path))) {
    m8c_cp0_sysfs_gpio_close(gpio);
    return false;
  }
  gpio->value_fd = open(direction_path, O_WRONLY | O_CLOEXEC);
  if (gpio->value_fd < 0) {
    m8c_cp0_sysfs_gpio_close(gpio);
    return false;
  }
  return m8c_cp0_sysfs_gpio_set(gpio, initial_value);
}

bool m8c_cp0_sysfs_gpio_set(
    m8c_cp0_sysfs_gpio *gpio,
    bool logical_value) {
  if (gpio == NULL) {
    return false;
  }
  const bool physical = gpio->active_high ? logical_value : !logical_value;
  const char value = physical ? '1' : '0';

  if (gpio->value_fd >= 0) {
    if (strncmp(
            gpio->root, "/dev/gpiochip",
            strlen("/dev/gpiochip")) == 0) {
      struct gpio_v2_line_values values = {
          .bits = physical ? 1u : 0u,
          .mask = 1u,
      };
      return ioctl(
                 gpio->value_fd,
                 GPIO_V2_LINE_SET_VALUES_IOCTL,
                 &values) == 0;
    }
    if (lseek(gpio->value_fd, 0, SEEK_SET) < 0) {
      return false;
    }
    return write_all(gpio->value_fd, &value, 1);
  }

  char value_path[192];
  if (!make_gpio_path(gpio, "value", value_path, sizeof(value_path))) {
    return false;
  }
  return write_path(value_path, (const char[]){value, '\0'});
}

void m8c_cp0_sysfs_gpio_close(m8c_cp0_sysfs_gpio *gpio) {
  if (gpio == NULL) {
    return;
  }
  if (gpio->value_fd >= 0) {
    close(gpio->value_fd);
  }
  gpio->value_fd = -1;
}

bool m8c_cp0_hat_power_set(
    const char *brightness_path,
    bool enabled) {
  if (brightness_path == NULL || brightness_path[0] == '\0') {
    return false;
  }
  return write_path(brightness_path, enabled ? "1" : "0");
}
