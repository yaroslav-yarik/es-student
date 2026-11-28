#include "platform.h"

#include "hardware/gpio.h"
#include "pico/stdlib.h"

static const unsigned led_pin = 25;
static const unsigned button_pins[PLATFORM_BUTTON_COUNT] = {15, 14};

void platform_init(void)
{
    stdio_init_all();
    gpio_init(led_pin);
    gpio_set_dir(led_pin, GPIO_OUT);
    for (unsigned i = 0; i < PLATFORM_BUTTON_COUNT; ++i) {
        gpio_init(button_pins[i]);
        gpio_set_dir(button_pins[i], GPIO_IN);
        gpio_pull_up(button_pins[i]);
    }
}

void platform_led_set(bool on)
{
    gpio_put(led_pin, on);
}

bool platform_button_read(platform_button_t button)
{
    return !gpio_get(button_pins[button]);
}
