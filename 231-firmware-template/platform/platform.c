#include "platform.h"

#include "hardware/gpio.h"
#include "pico/stdlib.h"

static const unsigned led_pin = 25;
static const unsigned button_pin = 15;

void platform_init(void)
{
    stdio_init_all();
    gpio_init(led_pin);
    gpio_set_dir(led_pin, GPIO_OUT);
    gpio_init(button_pin);
    gpio_set_dir(button_pin, GPIO_IN);
    gpio_pull_up(button_pin);
}

void platform_led_set(bool on)
{
    gpio_put(led_pin, on);
}

bool platform_button_read(void)
{
    return !gpio_get(button_pin);
}
