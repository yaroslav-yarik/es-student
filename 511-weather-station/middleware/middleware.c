#include "middleware.h"

#include "ili9341/ili9341-driver.h"

static bool read_sensor(void *context, uint8_t reg, uint8_t *buffer, size_t length)
{
    const pif_t *platform = context;
    return platform->i2c.read(platform->i2c.context, reg, buffer, length);
}

static bool write_sensor(void *context, uint8_t reg, const uint8_t *data, size_t size)
{
    const pif_t *platform = context;
    return platform->i2c.write(platform->i2c.context, reg, data, size);
}

static uint64_t sensor_time_us(void *context)
{
    const pif_t *platform = context;
    return platform->now_us();
}

middleware_t middleware_init(pif_t *platform)
{
    static ili9341_driver_t panel;
    static display_mif_t display;
    static bme280_t sensor;

    sensor = (bme280_t){
        .interface = platform,
        .read = read_sensor,
        .write = write_sensor,
        .time_us = sensor_time_us,
    };
    ili9341_init(&panel, &display, &platform->spi, &platform->cs, &platform->dc,
                  &platform->reset, &platform->backlight, &platform->time);
    const bool display_ready = ili9341_start(&panel);
    if (display_ready) {
        ili9341_set_backlight(&panel, true);
    }
    return (middleware_t){
        .sensor = &sensor,
        .display = display_ready ? &display : NULL,
        .time = &platform->time,
    };
}
