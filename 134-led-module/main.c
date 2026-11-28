#include "device.h"
#include "hardware/gpio.h"
#include "led.h"
#include "log.h"
#include "pico/stdlib.h"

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

static void handle_command(int command)
{
    if (command == 'e' || command == 'd') {
        led_set(command == 'e');
        LOG_INF("led %s\n", led_is_on() ? "on" : "off");
    } else if (command == 'v') {
        log_version();
    } else if (command == 'i') {
        device_info();
    } else {
        LOG_ERR("unknown command: %c\n", command);
    }
}

int main(void)
{
    stdio_init_all();
    led_init();
    gpio_init(BUTTON_PIN);
    gpio_set_dir(BUTTON_PIN, GPIO_IN);
    gpio_pull_up(BUTTON_PIN);

    bool previous = true;
    while (true) {
        const bool current = get_button_debounce(BUTTON_PIN);
        if (previous && !current) {
            led_toggle();
            LOG_INF("led %s\n", led_is_on() ? "on" : "off");
        }
        previous = current;

        const int command = getchar_timeout_us(0);
        if (command == PICO_ERROR_TIMEOUT) {
            continue;
        }
        if (command != 'i') {
            LOG_DBG("got %c\n", command);
        }
        handle_command(command);
    }
}
