#include "api-commands.h"

#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "button-task/button-task.h"
#include "block-task/block-task.h"
#include "device/device.h"
#include "edge-task/edge-task.h"
#include "firmware.h"
#include "led-task/led-task.h"
#include "pi-task/pi-task.h"
#include "profiling/profiling.h"
#include "systime/systime.h"
#include "uart-task/uart-task.h"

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

static bool scope_active;

static bool uart_unavailable(void)
{
    return scope_active || uart_task_busy();
}

static void print_edge(platform_line_mode_t mode, bool ok, uint32_t rise_us, uint32_t fall_us)
{
    const char *name = mode == PLATFORM_LINE_PUSH_PULL ? "pp" : "od";
    if (ok) {
        printf("edge %s: rise %.1f ms, fall %.1f ms\n", name, rise_us / 1000.0, fall_us / 1000.0);
    } else {
        printf("edge %s: timeout\n", name);
    }
}

static void cmd_edge(const command_t *command)
{
    if (command->truncated || command->argc != 1 ||
        (strcmp(command->argv[0], "pp") != 0 && strcmp(command->argv[0], "od") != 0)) {
        puts("error: usage edge pp|od");
        return;
    }
    const platform_line_mode_t mode = strcmp(command->argv[0], "pp") == 0 ?
        PLATFORM_LINE_PUSH_PULL : PLATFORM_LINE_OPEN_DRAIN;
    if (scope_active || !edge_task_start(mode, print_edge)) {
        puts("error: edge is busy");
    }
}

static void print_uart(const char *prefix, const uint8_t *data, size_t size, uint32_t errors)
{
    for (const char *cursor = prefix; *cursor; ++cursor) {
        putchar((unsigned char)*cursor);
    }
    for (size_t i = 0; i < size; ++i) {
        putchar(isprint(data[i]) ? data[i] : '.');
    }
    printf(" err:");
    if (errors == 0) {
        printf(" none");
    }
    if (errors & PLATFORM_UART_FE) {
        printf(" FE");
    }
    if (errors & PLATFORM_UART_PE) {
        printf(" PE");
    }
    if (errors & PLATFORM_UART_BE) {
        printf(" BE");
    }
    if (errors & PLATFORM_UART_OE) {
        printf(" OE");
    }
    putchar('\n');
}

static void cmd_loop(const command_t *command)
{
    if (command->truncated || command->argc != 1 ||
        (strcmp(command->argv[0], "internal") != 0 && strcmp(command->argv[0], "pins") != 0)) {
        puts("error: usage loop internal|pins");
    } else if (uart_unavailable()) {
        puts("error: uart is busy");
    } else {
        platform_uart_loop_set(strcmp(command->argv[0], "internal") == 0);
        printf("loop: %s\n", command->argv[0]);
    }
}

static void print_echo(const uint8_t *data, size_t size, uint32_t errors)
{
    print_uart("rx: ", data, size, errors);
}

static void print_link_back(const uint8_t *data, size_t size, uint32_t errors)
{
    print_uart("1->0: ", data, size, errors);
}

static void print_link_forth(const uint8_t *data, size_t size, uint32_t errors)
{
    print_uart("0->1: ", data, size, errors);
    if (!uart_task_start(PLATFORM_UART1, PLATFORM_UART0, data, size, print_link_back)) {
        puts("error: uart is busy");
    }
}

static void send_argument(const command_t *command, const char *usage, platform_uart_t receiver,
                          uart_task_callback_t complete)
{
    enum { FIFO_LENGTH = 32 };
    if (command->truncated || command->argc != 1) {
        puts(usage);
        return;
    }
    const char *text = command->argv[0];
    const size_t length = strlen(text);
    if (length > FIFO_LENGTH) {
        puts("error: text longer than 32");
    } else if (uart_unavailable() ||
               !uart_task_start(PLATFORM_UART0, receiver, (const uint8_t *)text, length, complete)) {
        puts("error: uart is busy");
    }
}

static void cmd_echo(const command_t *command)
{
    send_argument(command, "error: usage echo <text>", PLATFORM_UART0, print_echo);
}

static void cmd_link(const command_t *command)
{
    if (!uart_unavailable()) {
        platform_uart_loop_set(false);
    }
    send_argument(command, "error: usage link <text>", PLATFORM_UART1, print_link_forth);
}

static void cmd_baud_shift(const command_t *command)
{
    if (command->truncated || command->argc != 1) {
        puts("error: usage baud_shift <percent>");
        return;
    }
    char *end = NULL;
    errno = 0;
    const char *arg = command->argv[0];
    const long shift = strtol(arg, &end, 10);
    if (end == arg || *end != '\0') {
        puts("error: usage baud_shift <percent>");
    } else if (errno == ERANGE || shift < -50 || shift > 50) {
        puts("error: percent must be -50..50");
    } else if (uart_unavailable()) {
        puts("error: uart is busy");
    } else {
        const uint32_t baud = platform_uart_baud_set(PLATFORM_UART1, (uint32_t)(115200 * (100 + shift) / 100));
        printf("baud_shift: uart1 %" PRIu32 " baud\n", baud);
    }
}

static const char *const parity_names[] = {"none", "even", "odd"};

static int parity_index(const char *argument)
{
    for (int i = 0; i < 3; ++i) {
        if (strcmp(argument, parity_names[i]) == 0) {
            return i;
        }
    }
    return -1;
}

static void cmd_parity(const command_t *command)
{
    int first = -1;
    int second = -1;
    if (!command->truncated && command->argc == 2) {
        first = parity_index(command->argv[0]);
        second = parity_index(command->argv[1]);
    }
    if (first < 0 || second < 0) {
        puts("error: usage parity none|even|odd none|even|odd");
    } else if (uart_unavailable()) {
        puts("error: uart is busy");
    } else {
        platform_uart_parity_set(PLATFORM_UART0, (platform_parity_t)first);
        platform_uart_parity_set(PLATFORM_UART1, (platform_parity_t)second);
        printf("parity: uart0 %s, uart1 %s\n", parity_names[first], parity_names[second]);
    }
}

static void print_text(const uint8_t *data, size_t size, uint32_t errors)
{
    char prefix[30];
    snprintf(prefix, sizeof(prefix), "text: %zu chars ", size);
    print_uart(prefix, data, size, errors);
}

static void cmd_text(const command_t *command)
{
    (void)command;
    static const uint8_t text_line[] = "0123456789ABCDEFGHIJKLMNOPQRSTUV";
    if (uart_unavailable()) {
        puts("error: uart is busy");
        return;
    }
    platform_uart_loop_set(false);
    uart_task_start(PLATFORM_UART1, PLATFORM_UART0, text_line, sizeof(text_line) - 1, print_text);
}

static bool block_uses_irq;
static uint8_t block_payload[UART_TASK_MAX];

static void print_block(const uint8_t *data, size_t size, uint32_t errors)
{
    platform_uart_rx_irq_set(false);
    const bool matches = size != 0 && memcmp(data, block_payload, size) == 0;
    char prefix[56];
    snprintf(prefix, sizeof(prefix), "block %s: %zu/%u %s,",
             block_uses_irq ? "irq" : "poll", size, UART_TASK_MAX,
             matches ? "match" : "mismatch");
    print_uart(prefix, data, 0, errors);
}

static void cmd_block(const command_t *command)
{
    if (command->truncated || command->argc != 1 ||
        (strcmp(command->argv[0], "irq") != 0 && strcmp(command->argv[0], "poll") != 0)) {
        puts("error: usage block irq|poll");
        return;
    }
    if (uart_unavailable()) {
        puts("error: uart is busy");
        return;
    }
    platform_uart_loop_set(false);
    for (size_t i = 0; i < sizeof(block_payload); ++i) {
        block_payload[i] = (uint8_t)i;
    }
    block_uses_irq = strcmp(command->argv[0], "irq") == 0;
    if (uart_task_start(PLATFORM_UART1, PLATFORM_UART0, block_payload, sizeof(block_payload), print_block)) {
        platform_uart_rx_irq_set(block_uses_irq);
    } else {
        puts("error: uart is busy");
    }
}

enum { SCOPE_BAUD_MIN = 9600, SCOPE_BAUD_MAX = 115200, SCOPE_TEXT_MAX = 4 };
static uint32_t scope_baud;
static uint8_t scope_rx[SCOPE_TEXT_MAX];
static size_t scope_rx_size;
static uint32_t scope_errors;

static void scope_complete_rx(const uint8_t *data, size_t size, uint32_t errors)
{
    scope_rx_size = size <= sizeof(scope_rx) ? size : sizeof(scope_rx);
    memcpy(scope_rx, data, scope_rx_size);
    scope_errors = errors;
}

static void print_scope(const uint16_t *samples, uint32_t count, uint32_t capture_us)
{
    (void)capture_us;
    platform_uart_baud_set(PLATFORM_UART0, SCOPE_BAUD_MAX);
    platform_uart_baud_set(PLATFORM_UART1, SCOPE_BAUD_MAX);
    scope_active = false;

    char prefix[72];
    snprintf(prefix, sizeof(prefix), "scope: %" PRIu32 " samples, %u Hz, %" PRIu32 " baud, uart1 ",
             count, PLATFORM_SAMPLE_RATE_HZ, scope_baud);
    print_uart(prefix, scope_rx, scope_rx_size, scope_errors);
    for (uint32_t i = 0; i < count; ++i) {
        printf("%u%c", (unsigned)samples[i], (i % 16 == 15 || i + 1 == count) ? '\n' : ' ');
    }
    puts("scope: end");
}

static void cmd_scope(const command_t *command)
{
    uint32_t baud;
    if (command->truncated || command->argc != 2 ||
        !parse_u32(command->argv[0], &baud) || baud < SCOPE_BAUD_MIN || baud > SCOPE_BAUD_MAX ||
        strlen(command->argv[1]) > SCOPE_TEXT_MAX) {
        puts("error: usage scope <baud> <text>");
        return;
    }
    if (uart_unavailable()) {
        puts("error: uart is busy");
        return;
    }
    if (edge_task_busy()) {
        puts("error: adc busy");
        return;
    }
    platform_uart_loop_set(false);
    platform_uart_baud_set(PLATFORM_UART0, baud);
    platform_uart_baud_set(PLATFORM_UART1, baud);
    platform_uart_parity_set(PLATFORM_UART0, PLATFORM_PARITY_NONE);
    platform_uart_parity_set(PLATFORM_UART1, PLATFORM_PARITY_NONE);
    scope_baud = baud;
    scope_rx_size = 0;
    scope_errors = 0;
    if (!block_task_start(PLATFORM_BLOCK_MAX, print_scope)) {
        platform_uart_baud_set(PLATFORM_UART0, SCOPE_BAUD_MAX);
        platform_uart_baud_set(PLATFORM_UART1, SCOPE_BAUD_MAX);
        puts("error: adc busy");
        return;
    }
    scope_active = true;
    uart_task_start(PLATFORM_UART0, PLATFORM_UART1, (const uint8_t *)command->argv[1],
                    strlen(command->argv[1]), scope_complete_rx);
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
    {"edge", "rise and fall of the RC line: edge pp|od", cmd_edge},
    {"loop", "UART0 loopback: loop internal|pins", cmd_loop},
    {"echo", "text through UART0 and back: echo <text>", cmd_echo},
    {"link", "text from UART0 to UART1 and back", cmd_link},
    {"baud_shift", "shift UART1 baud rate", cmd_baud_shift},
    {"text", "32 characters from UART1 to UART0", cmd_text},
    {"parity", "parity of UART0 and UART1", cmd_parity},
    {"block", "64 bytes from UART1 to UART0: block irq|poll", cmd_block},
    {"scope", "UART0 line on ADC: scope <baud> <text>", cmd_scope},
    {0},
};
