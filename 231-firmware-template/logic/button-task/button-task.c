#include "button-task.h"

#include "platform/platform.h"
#include "systime/systime.h"

typedef enum { RELEASED, CHECK_PRESS, PRESSED, CHECK_RELEASE } button_state_t;

static const uint64_t debounce_us = 20000;
static button_state_t state;
static uint64_t started;
static uint32_t presses;
static button_task_callback_t on_press;

void button_task_init(button_task_callback_t callback)
{
    state = RELEASED;
    presses = 0;
    on_press = callback;
}

void button_task_handle(void)
{
    const bool raw = platform_button_read();
    const uint64_t now = systime_us();
    switch (state) {
    case RELEASED:
        if (raw) {
            started = now;
            state = CHECK_PRESS;
        }
        break;
    case CHECK_PRESS:
        if (!raw) {
            state = RELEASED;
        } else if (now - started >= debounce_us) {
            state = PRESSED;
            ++presses;
            if (on_press) {
                on_press();
            }
        }
        break;
    case PRESSED:
        if (!raw) {
            started = now;
            state = CHECK_RELEASE;
        }
        break;
    case CHECK_RELEASE:
        if (raw) {
            state = PRESSED;
        } else if (now - started >= debounce_us) {
            state = RELEASED;
        }
        break;
    }
}

bool button_task_is_pressed(void)
{
    return state == PRESSED || state == CHECK_RELEASE;
}

uint32_t button_task_get_press_count(void)
{
    return presses;
}
