#include "api-commands.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "button-task/button-task.h"
#include "device/device.h"
#include "firmware.h"
#include "led-task/led-task.h"
#include "pi-task/pi-task.h"
#include "profiling/profiling.h"
#include "systime/systime.h"
#include "platform/platform.h"

static bool parse_u32(const char *arg, uint32_t *output)
{
    if (*arg == '\0' || arg[strspn(arg, "0123456789")] != '\0') {
        return false;
    }
    errno = 0;
    unsigned long value = strtoul(arg, NULL, 10);
    if (errno == ERANGE || value > UINT32_MAX) {
        return false;
    }
    *output = (uint32_t)value;
    return true;
}

static void info(const command_t *command)
{
    (void)command;
    device_info_t device;
    device_get_info(&device);
    printf("name: %s\nversion: %s\nproject: %s\nrepo: %s\nboard: %s\nserial: %s\n",
           FIRMWARE_NAME, FIRMWARE_VERSION, FIRMWARE_PROJECT, FIRMWARE_REPO, FIRMWARE_BOARD, device.serial);
    printf("chip: manufacturer 0x%03" PRIx32 ", part 0x%04" PRIx32 ", revision %" PRIu32 "\n",
           device.manufacturer, device.part, device.revision);
    printf("pico-sdk: %s\n", device.sdk);
}

static void uptime(const command_t *command)
{
    (void)command;
    printf("uptime: %" PRIu64 " ms\n", systime_ms());
}

static void print_led(void)
{
    static const char *const states[] = {"off", "on", "blink"};
    printf("led: %s, period %" PRIu32 " ms\n", states[led_task_get_state()], led_task_get_period_ms());
}

static void led_enable(const command_t *command)
{
    (void)command;
    led_task_set_state(LED_STATE_ON);
    print_led();
}

static void led_disable(const command_t *command)
{
    (void)command;
    led_task_set_state(LED_STATE_OFF);
    print_led();
}

static void led_blink(const command_t *command)
{
    (void)command;
    led_task_set_state(LED_STATE_BLINK);
    print_led();
}

static void led_period(const command_t *command)
{
    uint32_t period;
    if (command->argc != 1 || !parse_u32(command->argv[0], &period)) {
        puts("error: usage led_period <period_ms>");
        return;
    }
    if (period == 0) {
        puts("error: period_ms must be greater than 0");
        return;
    }
    led_task_set_period_ms(period);
    print_led();
}

static void button(const command_t *command)
{
    (void)command;
    printf("button: %s, presses %" PRIu32 "\n",
           button_task_is_pressed() ? "pressed" : "released", button_task_get_press_count());
}

static void pi_start(const command_t *command)
{
    uint32_t terms = 1000000;
    if (command->argc > 1 || (command->argc == 1 && !parse_u32(command->argv[0], &terms))) {
        puts("error: usage pi_start [<terms>]");
        return;
    }
    if (terms == 0) {
        puts("error: terms must be greater than 0");
        return;
    }
    if (!pi_task_start(terms)) {
        puts("error: pi is busy");
        return;
    }
    printf("pi: started, %" PRIu32 " terms\n", terms);
}

static void pi(const command_t *command)
{
    (void)command;
    const pi_result_t result = pi_task_get_result();
    switch (result.state) {
    case PI_NOT_STARTED:
        puts("pi: not started");
        break;
    case PI_RUNNING:
        puts("pi: running");
        break;
    case PI_READY:
        printf("pi: %.9f in %" PRIu64 " ms\n", result.value, result.duration_ms);
        break;
    }
}

static void profiling(const command_t *command)
{
    (void)command;
#if PROFILING_ENABLED
    profiling_result_t result;
    for (unsigned i = 0; profiling_get(i, &result); ++i) {
        const uint64_t mean = result.count ? result.total_us * 100 / result.count : 0;
        printf("%-10s count %" PRIu32 " mean %" PRIu64 ".%02" PRIu64 " us max %" PRIu32 " us\n",
               result.name, result.count, mean / 100, mean % 100, result.max_us);
    }
#else
    puts("profiling is disabled in this build");
#endif
}

static void reset_profiling(const command_t *command)
{
    (void)command;
    profiling_reset();
    puts("profiling reset");
}

static void cmd_get_voltage(const command_t *command)
{
    (void)command;
    printf("voltage: %.3f V\n", (double)platform_voltage_read());
}

static void cmd_get_temp(const command_t *command)
{
    (void)command;
    printf("temp: %.1f C\n", (double)platform_temp_read());
}

void api_print_telemetry(const telemetry_record_t *record)
{
    printf("tm: %" PRIu64 " %.3f %.1f\n", record->time_us,
           (double)record->voltage_v, (double)record->temp_c);
}

static void cmd_tm_start(const command_t *command)
{
    uint32_t period_ms = 100;
    if (command->truncated || command->argc > 1 ||
        (command->argc == 1 && !parse_u32(command->argv[0], &period_ms))) {
        puts("error: usage tm_start [<period_ms>]");
        return;
    }
    if (!telemetry_task_start(period_ms)) {
        puts("error: period_ms must be at least 10");
        return;
    }
    printf("telemetry: started, period %" PRIu32 " ms\n", period_ms);
}

static void cmd_tm_stop(const command_t *command)
{
    (void)command;
    telemetry_task_stop();
    puts("telemetry: stopped");
}

static void cmd_charge_on(const command_t *command)
{
    (void)command;
    platform_charge_set(true);
    puts("charge: on");
}

static void cmd_charge_off(const command_t *command)
{
    (void)command;
    platform_charge_set(false);
    puts("charge: off");
}


const api_command_t api_commands[] = {
    {"info", "device passport", info},
    {"uptime", "time since reset", uptime},
    {"led_enable", "turn on LED", led_enable},
    {"led_disable", "turn off LED", led_disable},
    {"led_blink", "blink LED", led_blink},
    {"led_period", "set blink period", led_period},
    {"button", "button state and press count", button},
    {"pi_start", "start calculating pi", pi_start},
    {"pi", "calculation state and result", pi},
    {"profiling", "stopwatch times", profiling},
    {"profiling_reset", "reset stopwatches", reset_profiling},
    {"get_voltage", "measure voltage on GP26", cmd_get_voltage},
    {"get_temp", "measure chip temperature", cmd_get_temp},
    {"tm_start", "start periodic measurement stream", cmd_tm_start},
    {"tm_stop", "stop periodic measurement stream", cmd_tm_stop},
    {"charge_on", "drive the RC charging output high", cmd_charge_on},
    {"charge_off", "drive the RC charging output low", cmd_charge_off},
    {0},
};
