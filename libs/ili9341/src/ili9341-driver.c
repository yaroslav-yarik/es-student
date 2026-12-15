/* Based on the ant-lab course (MIT). See LICENSE-ant-lab.txt. */

#include "ili9341/ili9341-driver.h"

enum {
    RDDMADCTL = 0x0B,
    SLPOUT = 0x11,
    DISPON = 0x29,
    CASET = 0x2A,
    PASET = 0x2B,
    RAMWR = 0x2C,
    MADCTL = 0x36,
    COLMOD = 0x3A,
    RDID4 = 0xD3,
    READ_INDEX = 0xD9,
    ID_FIRST_INDEX = 0x12,
    PORTRAIT_BGR = 0x48,
    RGB565 = 0x55,
    PIXELS_PER_WRITE = 64
};

void ili9341_init(ili9341_driver_t *driver, display_mif_t *display,
                  spi_pif_t *spi, gpio_pif_t *cs, gpio_pif_t *dc,
                  gpio_pif_t *reset, gpio_pif_t *backlight, time_pif_t *time)
{
    *driver = (ili9341_driver_t){
        .bus = {.spi = spi, .cs = cs, .dc = dc},
        .reset = reset,
        .backlight = backlight,
        .time = time,
    };
    *display = (display_mif_t){
        .context = driver,
        .width = ILI9341_WIDTH,
        .height = ILI9341_HEIGHT,
        .write = ili9341_display_write,
        .fill = ili9341_display_fill,
    };
}

static void reset_panel(const ili9341_driver_t *driver)
{
    driver->reset->set(driver->reset->context, false);
    driver->time->delay_ms(driver->time->context, 20);
    driver->reset->set(driver->reset->context, true);
    driver->time->delay_ms(driver->time->context, 150);
}

void ili9341_set_backlight(const ili9341_driver_t *driver, bool enabled)
{
    driver->backlight->set(driver->backlight->context, enabled);
}

bool ili9341_write_command(const ili9341_driver_t *driver, uint8_t command,
                            const uint8_t *data, size_t size)
{
    return ili9341_bus_write_command(&driver->bus, command, data, size);
}

bool ili9341_read_command(const ili9341_driver_t *driver, uint8_t command,
                           uint8_t *buffer, size_t length)
{
    return ili9341_bus_read_command(&driver->bus, command, buffer, length);
}

bool ili9341_start(const ili9341_driver_t *driver)
{
    const uint8_t format = RGB565;
    const uint8_t orientation = PORTRAIT_BGR;

    ili9341_set_backlight(driver, false);
    reset_panel(driver);
    if (!ili9341_write_command(driver, SLPOUT, NULL, 0))
        return false;
    driver->time->delay_ms(driver->time->context, 120);

    if (!ili9341_write_command(driver, COLMOD, &format, 1) ||
        !ili9341_write_command(driver, MADCTL, &orientation, 1) ||
        !ili9341_write_command(driver, DISPON, NULL, 0))
        return false;

    ili9341_set_backlight(driver, true);
    return true;
}

bool ili9341_read_id(const ili9341_driver_t *driver, uint16_t *id)
{
    if (id == NULL)
        return false;

    uint8_t reply[2];
    for (size_t i = 0; i < sizeof reply; ++i) {
        uint8_t index = (uint8_t)(ID_FIRST_INDEX + i);
        if (!ili9341_write_command(driver, READ_INDEX, &index, 1) ||
            !ili9341_read_command(driver, RDID4, &reply[i], 1))
            return false;
    }

    uint16_t value = (uint16_t)(((uint16_t)reply[0] << 8) | reply[1]);
    if (value == 0 || value == UINT16_MAX)
        return false;

    *id = value;
    return true;
}

static bool verify_orientation(const ili9341_driver_t *driver, uint8_t expected)
{
    uint8_t actual;
    return ili9341_write_command(driver, MADCTL, &expected, 1) &&
           ili9341_read_command(driver, RDDMADCTL, &actual, 1) &&
           actual == expected;
}

bool ili9341_bus_test(const ili9341_driver_t *driver)
{
    uint8_t original;
    if (!ili9341_read_command(driver, RDDMADCTL, &original, 1))
        return false;

    bool first = verify_orientation(driver, 0x48);
    bool second = verify_orientation(driver, 0xA8);
    bool restored = verify_orientation(driver, original);
    return first && second && restored;
}

static uint16_t rgb565(uint32_t color)
{
    return (uint16_t)(((color >> 8) & 0xF800u) |
                      ((color >> 5) & 0x07E0u) |
                      ((color >> 3) & 0x001Fu));
}

static void pack_word(uint8_t *bytes, uint16_t value)
{
    bytes[0] = (uint8_t)(value >> 8);
    bytes[1] = (uint8_t)value;
}

static bool set_range(const ili9341_driver_t *driver, uint8_t command,
                       uint16_t start, uint16_t stop)
{
    uint8_t bytes[4];
    pack_word(bytes, start);
    pack_word(bytes + 2, stop);
    return ili9341_write_command(driver, command, bytes, sizeof bytes);
}

static bool write_area(const ili9341_driver_t *driver,
                        uint16_t x, uint16_t y, uint16_t width, uint16_t height,
                        const uint32_t *pixels, uint32_t color)
{
    if (width == 0 || height == 0 ||
        (uint32_t)x + width > ILI9341_WIDTH ||
        (uint32_t)y + height > ILI9341_HEIGHT)
        return false;

    const ili9341_bus_t *bus = &driver->bus;
    if (!set_range(driver, CASET, x, (uint16_t)(x + width - 1)) ||
        !set_range(driver, PASET, y, (uint16_t)(y + height - 1)) ||
        !ili9341_bus_begin_write(bus, RAMWR))
        return false;

    uint8_t bytes[2 * PIXELS_PER_WRITE];
    if (pixels == NULL) {
        uint16_t fill = rgb565(color);
        for (size_t i = 0; i < PIXELS_PER_WRITE; ++i)
            pack_word(bytes + 2 * i, fill);
    }

    uint32_t remaining = (uint32_t)width * height;
    bool written = true;
    while (written && remaining != 0) {
        size_t count = remaining < PIXELS_PER_WRITE ? remaining : PIXELS_PER_WRITE;
        if (pixels != NULL) {
            for (size_t i = 0; i < count; ++i)
                pack_word(bytes + 2 * i, rgb565(*pixels++));
        }
        written = ili9341_bus_write_data(bus, bytes, 2 * count);
        remaining -= count;
    }

    ili9341_bus_end(bus);
    return written;
}

bool ili9341_display_write(void *context, uint16_t x, uint16_t y,
                            uint16_t width, uint16_t height, const uint32_t *pixels)
{
    return pixels != NULL && write_area(context, x, y, width, height, pixels, 0);
}

bool ili9341_display_fill(void *context, uint16_t x, uint16_t y,
                           uint16_t width, uint16_t height, uint32_t color)
{
    return write_area(context, x, y, width, height, NULL, color);
}
