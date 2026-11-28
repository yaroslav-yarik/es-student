#include "api/api.h"
#include "block-task/block-task.h"
#include "button-task/button-task.h"
#include "firmware.h"
#include "led-task/led-task.h"
#include "logging/log.h"
#include "pi-task/pi-task.h"
#include "platform/platform.h"
#include "telemetry-task/telemetry-task.h"
#include "profiling/profiling.h"
#include "stdio-text-protocol/stdio-text-protocol.h"
#include "stream-task/stream-task.h"

enum { TIMER_LOOP, TIMER_COMMAND, TIMER_LED, TIMER_BUTTON, TIMER_PI,
       TIMER_TELEMETRY, TIMER_BLOCK, TIMER_STREAM };

int main(void)
{
    platform_init();
    telemetry_task_init(api_print_telemetry);
    stream_task_init(api_send_frame);
    led_task_init();
    button_task_init(led_task_next_state);
    profiling_stopwatch_init(TIMER_LOOP, "loop");
    profiling_stopwatch_init(TIMER_COMMAND, "command");
    profiling_stopwatch_init(TIMER_LED, "led");
    profiling_stopwatch_init(TIMER_BUTTON, "button");
    profiling_stopwatch_init(TIMER_PI, "pi");
    profiling_stopwatch_init(TIMER_TELEMETRY, "telemetry");
    profiling_stopwatch_init(TIMER_BLOCK, "block");
    profiling_stopwatch_init(TIMER_STREAM, "stream");
    LOG_INF("%s %s\n", FIRMWARE_NAME, FIRMWARE_VERSION);

    while (true) {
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

        profiling_start(TIMER_TELEMETRY);
        telemetry_task_handle();
        profiling_stop(TIMER_TELEMETRY);

        profiling_start(TIMER_BLOCK);
        block_task_handle();
        profiling_stop(TIMER_BLOCK);

        profiling_start(TIMER_STREAM);
        stream_task_handle();
        profiling_stop(TIMER_STREAM);

        platform_watchdog_feed();
        profiling_stop(TIMER_LOOP);
    }
}
