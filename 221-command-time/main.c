#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "clock.h"
#include "command.h"
#include "device.h"
#include "led.h"
#include "log.h"
#include "memory.h"
#include "pico/stdlib.h"
#include "profiling.h"

enum { LINE_SIZE = 32 };
static const uint64_t BLINK_HALF_PERIOD_US = 500000;
// Roughly 585 cycles per term × 1,000,000 terms at 125 MHz gives 4.68 seconds.
static const uint CALC_PI_TERMS = 1000000;

static char line[LINE_SIZE];
static uint line_length;
static bool line_overflow;

static void blink(void)
{
    static uint64_t last_toggle_us;
    const uint64_t now_us = time_us_64();
    if (now_us - last_toggle_us >= BLINK_HALF_PERIOD_US) {
        last_toggle_us = now_us;
        led_toggle();
    }
}

static double calc_pi(uint terms)
{
    double sum = 0.0;
    double sign = 1.0;
    for (uint index = 0; index < terms; ++index) {
        sum += sign / (2.0 * index + 1.0);
        sign = -sign;
    }
    return 4.0 * sum;
}

static void cmd_calc_pi(void)
{
    const uint64_t start_us = time_us_64();
    const volatile double result = calc_pi(CALC_PI_TERMS);
    const uint64_t elapsed_us = time_us_64() - start_us;
    printf("pi: %.8f\n", result);
    printf("time: %" PRIu64 " ms\n", elapsed_us / 1000);
}

static void main_time_exec(void)
{
    printf("iteration avg %.2f us, max %" PRIu32 " us\n",
           (double)profiling_avg_us(), profiling_max_us());
}

static void main_time_reset(void)
{
    profiling_reset_max();
    puts("max reset");
}

static void ping(void)
{
    puts("pong");
}

const struct command_t commands[] = {
    {"info", device_info},
    {"version", log_version},
    {"ping", ping},
    {"mem_info", mem_info},
    {"fw_info", fw_info},
    {"dev_info", dev_info},
    {"boot_info", boot_info},
    {"clk_info", clk_info},
    {"uptime", uptime},
    {"calc_pi", cmd_calc_pi},
    {"main_time_exec", main_time_exec},
    {"main_time_reset", main_time_reset},
    {"clk_sys_low", clk_sys_low},
    {"clk_sys_default", clk_sys_default},
};

const uint command_count = sizeof(commands) / sizeof(commands[0]);

static void handle_command(const char *command)
{
    for (uint i = 0; i < command_count; ++i) {
        if (strcmp(command, commands[i].name) == 0) {
            if (commands[i].handler != NULL) {
                commands[i].handler();
            }
            return;
        }
    }
    LOG_ERR("unknown command: %s\n", command);
}

static void read_line(void)
{
    const int symbol = getchar_timeout_us(0);
    if (symbol < 0) {
        return;
    }
    if (symbol == '\r' || symbol == '\n') {
        if (line_length != 0) {
            putchar('\n');
            line[line_length] = '\0';
            if (line_overflow) {
                LOG_ERR("command too long\n");
            } else {
                handle_command(line);
            }
        }
        line_length = 0;
        line_overflow = false;
    } else if (symbol >= 32 && symbol <= 126) {
        putchar(symbol);
        if (line_length + 1 < LINE_SIZE) {
            line[line_length++] = (char)symbol;
        } else {
            line_overflow = true;
        }
    }
}

int main(void)
{
    stdio_init_all();
    led_init();
    profiling_init();

    while (true) {
        profiling_iteration();
        blink();
        read_line();
    }
}
