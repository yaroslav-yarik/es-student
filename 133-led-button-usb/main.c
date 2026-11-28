#include <stdio.h>

#include "hardware/gpio.h"
#include "pico/stdlib.h"

static const uint LED_PIN = 25;
static const uint BUTTON_PIN = 15;
static const uint32_t DEBOUNCE_US = 30000;

bool get_button_debounce(uint pin)
{
    static bool candidate = true;
    static bool stable = true;
    static uint32_t changed_at;
    const bool sample = gpio_get(pin);
    const uint32_t now = time_us_32();

    if (sample != candidate) {
        candidate = sample;
        changed_at = now;
    }
    if (now - changed_at >= DEBOUNCE_US) {
        stable = candidate;
    }
    return stable;
}

static void set_led(bool enabled)
{
    gpio_put(LED_PIN, enabled);
    printf("led %s\n", enabled ? "on" : "off");
}

static bool handle_command(int command, bool led)
{
    if (command == 'e') {
        set_led(true);
        return true;
    }
    if (command == 'd') {
        set_led(false);
        return false;
    }
    printf("unknown command: %c\n", command);
    return led;
}

int main(void)
{
    stdio_init_all();
    gpio_init(LED_PIN);
    gpio_set_dir(LED_PIN, GPIO_OUT);
    gpio_init(BUTTON_PIN);
    gpio_set_dir(BUTTON_PIN, GPIO_IN);
    gpio_pull_up(BUTTON_PIN);

    bool previous = true;
    bool led = false;
    while (true) {
        const bool current = get_button_debounce(BUTTON_PIN);
        if (previous && !current) {
            led = !led;
            set_led(led);
        }
        previous = current;

        const int command = getchar_timeout_us(0);
        if (command != PICO_ERROR_TIMEOUT) {
            led = handle_command(command, led);
        }
    }
}
