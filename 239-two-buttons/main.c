#include "api/api.h"
#include "button-task/button-task.h"
#include "firmware.h"
#include "led-task/led-task.h"
#include "logging/log.h"
#include "pi-task/pi-task.h"
#include "platform/platform.h"
#include "profiling/profiling.h"
#include "stdio-text-protocol/stdio-text-protocol.h"

enum { TIMER_LOOP, TIMER_COMMAND, TIMER_LED, TIMER_BUTTON, TIMER_PI };

int main(void)
{
    platform_init();
    led_task_init();
    button_task_init(PLATFORM_BUTTON_LEFT, led_task_next_state, led_task_blink);
    button_task_init(PLATFORM_BUTTON_RIGHT, led_task_next_period, 0);
    profiling_stopwatch_init(TIMER_LOOP, "loop");
    profiling_stopwatch_init(TIMER_COMMAND, "command");
    profiling_stopwatch_init(TIMER_LED, "led");
    profiling_stopwatch_init(TIMER_BUTTON, "button");
    profiling_stopwatch_init(TIMER_PI, "pi");
    LOG_INF("%s %s\n", FIRMWARE_NAME, FIRMWARE_VERSION);

    for (;;) {
        profiling_start(TIMER_LOOP);

        profiling_start(TIMER_COMMAND);
        const command_t *command = stdio_text_protocol_handle();
        if (command) {
            api_handle(command);
        }
        profiling_stop(TIMER_COMMAND);

        profiling_start(TIMER_LED);
        led_task_handle();
        profiling_stop(TIMER_LED);

        profiling_start(TIMER_BUTTON);
        button_task_handle();
        profiling_stop(TIMER_BUTTON);

        profiling_start(TIMER_PI);
        pi_task_handle();
        profiling_stop(TIMER_PI);

        profiling_stop(TIMER_LOOP);
    }
}
