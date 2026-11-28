#include "pico/stdlib.h"

enum { LED_PIN = 25, BUTTON_PIN = 15, DEBOUNCE_MS = 20 };

bool get_button_debounce(uint pin)
{
    static bool stable = true;
    static bool candidate = true;
    static absolute_time_t candidate_since;

    sleep_ms(1);
    const bool sample = gpio_get(pin);
    const absolute_time_t now = get_absolute_time();
    if (sample != candidate) {
        candidate = sample;
        candidate_since = now;
    } else if (candidate != stable &&
               absolute_time_diff_us(candidate_since, now) >= DEBOUNCE_MS * 1000) {
        stable = candidate;
    }
    return stable;
}

int main(void)
{
    gpio_init(LED_PIN);
    gpio_set_dir(LED_PIN, GPIO_OUT);
    gpio_init(BUTTON_PIN);
    gpio_set_dir(BUTTON_PIN, GPIO_IN);
    gpio_pull_up(BUTTON_PIN);

    bool led = false;
    bool previous = get_button_debounce(BUTTON_PIN);
    while (true) {
        const bool current = get_button_debounce(BUTTON_PIN);
        if (previous && !current) {
            led = !led;
            gpio_put(LED_PIN, led);
        }
        previous = current;
    }
}
