#include "led-task.h"

#include "platform/platform.h"
#include "systime/systime.h"

static led_state_t current_state;
static uint32_t period_ms = 1000;
static uint64_t previous;
static bool output;

void led_task_init(void)
{
    led_task_set_state(LED_STATE_BLINK);
}

void led_task_set_state(led_state_t state)
{
    current_state = state;
    previous = systime_us();
    output = state == LED_STATE_ON || state == LED_STATE_BLINK;
    platform_led_set(output);
}

led_state_t led_task_get_state(void)
{
    return current_state;
}

void led_task_set_period_ms(uint32_t period)
{
    period_ms = period;
    previous = systime_us();
}

uint32_t led_task_get_period_ms(void)
{
    return period_ms;
}

void led_task_next_state(void)
{
    led_task_set_state((led_state_t)((current_state + 1) % 3));
}

void led_task_handle(void)
{
    switch (current_state) {
    case LED_STATE_BLINK: {
        const uint64_t interval = (uint64_t)period_ms * 500;
        if (systime_period_elapsed(&previous, interval)) {
            const uint64_t now = systime_us();
            if (now - previous >= interval) {
                previous = now;
            }
            output = !output;
            platform_led_set(output);
        }
        break;
    }
    case LED_STATE_ON:
    case LED_STATE_OFF:
        break;
    }
}

void led_task_blink(void)
{
    led_task_set_state(LED_STATE_BLINK);
}

void led_task_next_period(void)
{
    switch (period_ms) {
    case 250: led_task_set_period_ms(500); break;
    case 500: led_task_set_period_ms(1000); break;
    default: led_task_set_period_ms(250); break;
    }
}
