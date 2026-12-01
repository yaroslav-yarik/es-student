#include "platform.h"

#include <stdio.h>
#include <string.h>

#include "hardware/i2c.h"
#include "pico/stdlib.h"

enum { SDA_PIN = 8, SCL_PIN = 9, BUS_BAUD = 100000, I2C_TIMEOUT_US = 30000 };

void platform_init(void)
{
    stdio_init_all();
    i2c_init(i2c0, BUS_BAUD);
    gpio_disable_pulls(SDA_PIN);
    gpio_set_function(SDA_PIN, GPIO_FUNC_I2C);
    gpio_disable_pulls(SCL_PIN);
    gpio_set_function(SCL_PIN, GPIO_FUNC_I2C);
}

bool platform_bme_read(void *interface, uint8_t reg, uint8_t *buffer, size_t length)
{
    const platform_bme_bus_t *bus = interface;
    const absolute_time_t deadline = make_timeout_time_us(I2C_TIMEOUT_US);
    if (i2c_write_blocking_until(i2c0, bus->address, &reg, 1, true, deadline) != 1) {
        return false;
    }
    return i2c_read_blocking_until(i2c0, bus->address, buffer, length, false, deadline) == (int)length;
}

bool platform_bme_write(void *interface, uint8_t reg, const uint8_t *data, size_t size)
{
    const platform_bme_bus_t *bus = interface;
    uint8_t bytes[257];
    if (size == 0 || size >= sizeof bytes) {
        return false;
    }
    bytes[0] = reg;
    memcpy(bytes + 1, data, size);
    return i2c_write_timeout_us(i2c0, bus->address, bytes, size + 1, false,
                                I2C_TIMEOUT_US) == (int)(size + 1);
}

uint64_t platform_time_us(void *interface)
{
    (void)interface;
    return time_us_64();
}

void platform_bme_log(void *interface, const char *message)
{
    (void)interface;
    puts(message);
}
