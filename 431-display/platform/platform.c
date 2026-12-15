#include "platform/platform.h"

#include "hardware/spi.h"
#include "pico/stdlib.h"

enum {
    DISPLAY_MISO_PIN = 16,
    DISPLAY_CS_PIN = 17,
    DISPLAY_SCK_PIN = 18,
    DISPLAY_MOSI_PIN = 19,
    DISPLAY_DC_PIN = 20,
    DISPLAY_RESET_PIN = 21,
    DISPLAY_BACKLIGHT_PIN = 22,
    DISPLAY_SPI_HZ = 10000000,
};

static void set_gpio(void *context, bool high)
{
    gpio_put(*(const uint *)context, high);
}

static bool get_gpio(void *context)
{
    return gpio_get(*(const uint *)context);
}

static gpio_pif_t init_output(uint *pin, bool high)
{
    gpio_init(*pin);
    gpio_put(*pin, high);
    gpio_set_dir(*pin, GPIO_OUT);
    return (gpio_pif_t){.context = pin, .set = set_gpio, .get = get_gpio};
}

static size_t read_spi(void *context, uint8_t *bytes, size_t count)
{
    return (size_t)spi_read_blocking(context, 0, bytes, count);
}

static size_t write_spi(void *context, const uint8_t *bytes, size_t count)
{
    return (size_t)spi_write_blocking(context, bytes, count);
}

static void delay_ms(void *context, uint32_t ms)
{
    (void)context;
    sleep_ms(ms);
}

static uint64_t now_ms(void *context)
{
    (void)context;
    return time_us_64() / 1000u;
}

pif_t *platform_init(void)
{
    static pif_t platform;
    static uint output_cs = DISPLAY_CS_PIN;
    static uint output_dc = DISPLAY_DC_PIN;
    static uint output_reset = DISPLAY_RESET_PIN;
    static uint output_backlight = DISPLAY_BACKLIGHT_PIN;

    platform.cs = init_output(&output_cs, true);
    platform.dc = init_output(&output_dc, false);
    platform.reset = init_output(&output_reset, true);
    platform.backlight = init_output(&output_backlight, false);

    spi_init(spi0, DISPLAY_SPI_HZ);
    spi_set_format(spi0, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
    gpio_set_function(DISPLAY_MISO_PIN, GPIO_FUNC_SPI);
    gpio_set_function(DISPLAY_SCK_PIN, GPIO_FUNC_SPI);
    gpio_set_function(DISPLAY_MOSI_PIN, GPIO_FUNC_SPI);
    gpio_pull_down(DISPLAY_MISO_PIN);
    platform.spi = (spi_pif_t){.context = spi0, .read = read_spi, .write = write_spi};
    platform.time = (time_pif_t){.delay_ms = delay_ms, .now_ms = now_ms};

    stdio_init_all();
    return &platform;
}
