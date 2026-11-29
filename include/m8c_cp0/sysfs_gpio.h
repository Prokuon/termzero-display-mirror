#ifndef M8C_CP0_SYSFS_GPIO_H
#define M8C_CP0_SYSFS_GPIO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct m8c_cp0_sysfs_gpio {
  char root[128];
  unsigned gpio;
  int value_fd;
  bool active_high;
} m8c_cp0_sysfs_gpio;

void m8c_cp0_sysfs_gpio_init(m8c_cp0_sysfs_gpio *gpio);
bool m8c_cp0_sysfs_gpio_open_output(
    m8c_cp0_sysfs_gpio *gpio,
    const char *root,
    unsigned gpio_number,
    bool active_high,
    bool initial_value);
bool m8c_cp0_sysfs_gpio_set(
    m8c_cp0_sysfs_gpio *gpio,
    bool logical_value);
void m8c_cp0_sysfs_gpio_close(m8c_cp0_sysfs_gpio *gpio);

bool m8c_cp0_hat_power_set(
    const char *brightness_path,
    bool enabled);

#endif

