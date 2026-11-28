#include "button-task.h"

#include "systime/systime.h"

typedef enum { RELEASED, CHECK_PRESS, PRESSED, CHECK_RELEASE } button_state_t;

struct button {
    button_state_t state;
    uint64_t edge_time;
    uint64_t pressed_at;
    uint32_t presses;
    bool long_handled;
    button_task_callback_t on_short;
    button_task_callback_t on_long;
};

static const uint64_t debounce_us = 20000;
static const uint64_t long_press_us = 1000000;
static struct button buttons[PLATFORM_BUTTON_COUNT];

void button_task_init(platform_button_t button, button_task_callback_t on_short, button_task_callback_t on_long)
{
    buttons[button] = (struct button){.on_short = on_short, .on_long = on_long};
}

static void sample_button(platform_button_t button, uint64_t now)
{
    struct button *b = &buttons[button];
    const bool raw = platform_button_read(button);
    switch (b->state) {
    case RELEASED:
        if (raw) {
            b->edge_time = now;
            b->state = CHECK_PRESS;
        }
        break;
    case CHECK_PRESS:
        if (!raw) {
            b->state = RELEASED;
        } else if (now - b->edge_time >= debounce_us) {
            b->state = PRESSED;
            b->pressed_at = b->edge_time;
            b->long_handled = false;
            ++b->presses;
            if (!b->on_long && b->on_short) {
                b->on_short();
            }
        }
        break;
    case PRESSED:
        if (!raw) {
            b->edge_time = now;
            b->state = CHECK_RELEASE;
        } else if (!b->long_handled && b->on_long && now - b->pressed_at >= long_press_us) {
            b->long_handled = true;
            b->on_long();
        }
        break;
    case CHECK_RELEASE:
        if (raw) {
            b->state = PRESSED;
        } else if (now - b->edge_time >= debounce_us) {
            b->state = RELEASED;
            if (b->on_long && !b->long_handled && b->on_short) {
                b->on_short();
            }
        }
        break;
    }
}

void button_task_handle(void)
{
    const uint64_t now = systime_us();
    for (unsigned i = 0; i < PLATFORM_BUTTON_COUNT; ++i) {
        sample_button((platform_button_t)i, now);
    }
}

bool button_task_is_pressed(platform_button_t button)
{
    const button_state_t state = buttons[button].state;
    return state == PRESSED || state == CHECK_RELEASE;
}

uint32_t button_task_get_press_count(platform_button_t button)
{
    return buttons[button].presses;
}
