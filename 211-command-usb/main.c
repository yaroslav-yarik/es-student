#include <stdio.h>
#include <string.h>

#include "command.h"
#include "device.h"
#include "led.h"
#include "log.h"
#include "memory.h"
#include "pico/stdlib.h"

enum { BUTTON_PIN = 15, DEBOUNCE_US = 30000, LINE_SIZE = 32 };

static char line[LINE_SIZE];
static uint line_length;
static bool line_overflow;

static void enable(void)
{
    led_set(true);
    LOG_INF("led on\n");
}

static void disable(void)
{
    led_set(false);
    LOG_INF("led off\n");
}

static void ping(void)
{
    puts("pong");
}

const struct command_t commands[] = {
    {"enable", enable},
    {"disable", disable},
    {"info", device_info},
    {"version", log_version},
    {"ping", ping},
    {"mem_info", mem_info},
    {"fw_info", fw_info},
    {"dev_info", dev_info},
    {"boot_info", boot_info},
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

static bool button_level(void)
{
    static bool candidate = true;
    static bool stable = true;
    static uint32_t changed_at;
    const bool sample = gpio_get(BUTTON_PIN);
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

int main(void)
{
    stdio_init_all();
    led_init();
    gpio_init(BUTTON_PIN);
    gpio_set_dir(BUTTON_PIN, GPIO_IN);
    gpio_pull_up(BUTTON_PIN);

    bool previous = true;
    while (true) {
        const bool current = button_level();
        if (previous && !current) {
            led_toggle();
            LOG_INF("led %s\n", led_is_on() ? "on" : "off");
        }
        previous = current;
        read_line();
    }
}
