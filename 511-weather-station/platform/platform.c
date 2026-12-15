#include "platform.h"

#include <string.h>

#include "hardware/i2c.h"
#include "hardware/spi.h"
#include "pico/stdlib.h"

enum {
    BME280_ADDRESS = 0x76,
    I2C_SDA_PIN = 8,
    I2C_SCL_PIN = 9,
    I2C_HZ = 100000,
    I2C_TIMEOUT_US = 30000,
    SPI_MISO_PIN = 16,
    SPI_CS_PIN = 17,
    SPI_SCK_PIN = 18,
    SPI_MOSI_PIN = 19,
    DISPLAY_DC_PIN = 20,
    DISPLAY_RESET_PIN = 21,
    DISPLAY_BACKLIGHT_PIN = 22,
    SPI_HZ = 10000000,
};

static uint cs_pin = SPI_CS_PIN;
static uint dc_pin = DISPLAY_DC_PIN;
static uint reset_pin = DISPLAY_RESET_PIN;
static uint backlight_pin = DISPLAY_BACKLIGHT_PIN;

static void set_gpio(void *context, bool value)
{
    const uint *pin = context;
    gpio_put(*pin, value);
}

static bool get_gpio(void *context)
{
    const uint *pin = context;
    return gpio_get(*pin);
}

static gpio_pif_t init_output(uint *pin, bool value)
{
    gpio_init(*pin);
    gpio_put(*pin, value);
    gpio_set_dir(*pin, GPIO_OUT);
    return (gpio_pif_t){.context = pin, .set = set_gpio, .get = get_gpio};
}

static size_t read_spi(void *context, uint8_t *buffer, size_t length)
{
    return (size_t)spi_read_blocking(context, 0, buffer, length);
}

static size_t write_spi(void *context, const uint8_t *data, size_t size)
{
    return (size_t)spi_write_blocking(context, data, size);
}

static bool read_i2c(void *context, uint8_t reg, uint8_t *buffer, size_t length)
{
    const absolute_time_t deadline = make_timeout_time_us(I2C_TIMEOUT_US);
    if (i2c_write_blocking_until(context, BME280_ADDRESS, &reg, 1, true, deadline) != 1) {
        return false;
    }
    return i2c_read_blocking_until(context, BME280_ADDRESS, buffer, length,
                                   false, deadline) == (int)length;
}

static bool write_i2c(void *context, uint8_t reg, const uint8_t *data, size_t size)
{
    uint8_t bytes[257];
    if (size == 0 || size >= sizeof bytes) {
        return false;
    }
    bytes[0] = reg;
    memcpy(bytes + 1, data, size);
    return i2c_write_timeout_us(context, BME280_ADDRESS, bytes, size + 1,
                                false, I2C_TIMEOUT_US) == (int)(size + 1);
}

static void delay_ms(void *context, uint32_t milliseconds)
{
    (void)context;
    sleep_ms(milliseconds);
}

static uint64_t now_ms(void *context)
{
    (void)context;
    return time_us_64() / 1000u;
}

pif_t *platform_init(void)
{
    static pif_t platform;

    i2c_init(i2c0, I2C_HZ);
    gpio_set_function(I2C_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL_PIN, GPIO_FUNC_I2C);
    platform.i2c = (i2c_pif_t){.context = i2c0, .read = read_i2c, .write = write_i2c};

    spi_init(spi0, SPI_HZ);
    spi_set_format(spi0, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
    gpio_set_function(SPI_MISO_PIN, GPIO_FUNC_SPI);
    gpio_pull_down(SPI_MISO_PIN);
    gpio_set_function(SPI_SCK_PIN, GPIO_FUNC_SPI);
    gpio_set_function(SPI_MOSI_PIN, GPIO_FUNC_SPI);
    platform.spi = (spi_pif_t){.context = spi0, .read = read_spi, .write = write_spi};
    platform.cs = init_output(&cs_pin, true);
    platform.dc = init_output(&dc_pin, false);
    platform.reset = init_output(&reset_pin, true);
    platform.backlight = init_output(&backlight_pin, false);
    platform.time = (time_pif_t){.delay_ms = delay_ms, .now_ms = now_ms};
    platform.now_us = time_us_64;

    stdio_init_all();
    return &platform;
}
