#include "api-commands.h"
#include "api.h"

#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "block-task/block-task.h"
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
    if (platform_adc_busy()) {
        puts("error: adc busy");
        return;
    }
    printf("voltage: %.3f V\n", (double)platform_voltage_read());
}

static void cmd_get_temp(const command_t *command)
{
    (void)command;
    if (platform_adc_busy()) {
        puts("error: adc busy");
        return;
    }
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
    if (platform_adc_busy()) {
        puts("error: adc busy");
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

static void cmd_timer_blink_start(const command_t *command)
{
    uint32_t period;
    if (command->truncated || command->argc != 1 ||
        !parse_u32(command->argv[0], &period)) {
        puts("error: usage timer_blink_start <period_ms>");
        return;
    }
    if (!platform_blink_start(period)) {
        puts("error: period_ms must be 10..60000");
        return;
    }
    led_task_set_state(LED_STATE_OFF);
    printf("timer_blink: started, period %" PRIu32 " ms\n", period);
}

static void cmd_timer_blink_stop(const command_t *command)
{
    (void)command;
    printf("timer_blink: stopped, %" PRIu32 " toggles\n", platform_blink_stop());
}

static void cmd_cap_start(const command_t *command)
{
    uint32_t count;
    uint32_t period;
    if (command->truncated || command->argc != 2 ||
        !parse_u32(command->argv[0], &count) ||
        !parse_u32(command->argv[1], &period)) {
        puts("error: usage cap_start <N> <period_us>");
        return;
    }
    if (count == 0 || count > PLATFORM_CAPTURE_MAX || period < 10) {
        puts("error: N must be 1..2000, period_us at least 10");
        return;
    }
    if (telemetry_task_get_state() == TELEMETRY_STATE_RUN ||
        !platform_capture_start(count, period)) {
        puts("error: adc busy");
        return;
    }
    printf("capture: started, %" PRIu32 " samples, period %" PRIu32 " us\n",
           count, period);
}

static void cmd_cap_dump(const command_t *command)
{
    (void)command;
    if (!platform_capture_done()) {
        puts("error: no capture");
        return;
    }
    platform_capture_t capture;
    platform_capture_get(&capture);
    printf("capture: %" PRIu32 " samples, period %" PRIu32 " us, interval "
           "%" PRIu32 "..%" PRIu32 " us, handler %.1f %%\n",
           capture.count, capture.period_us, capture.min_interval_us,
           capture.max_interval_us, (double)capture.handler_percent);
    for (uint32_t i = 0; i < capture.count; ++i) {
        if (i % 16 == 0) {
            printf("cap: %u", (unsigned)capture.samples[i]);
        } else {
            printf(" %u", (unsigned)capture.samples[i]);
        }
        if (i % 16 == 15 || i + 1 == capture.count) {
            putchar('\n');
        }
    }
}

static void print_dma_cap(const uint16_t *samples, uint32_t count, uint32_t duration)
{
    uint16_t min = samples[0];
    uint16_t max = min;
    uint32_t sum = 0;
    for (uint32_t i = 0; i < count; ++i) {
        const uint16_t sample = samples[i];
        if (sample < min) {
            min = sample;
        }
        if (sample > max) {
            max = sample;
        }
        sum += sample;
    }
    const uint32_t expected = (uint64_t)count * 1000000 / PLATFORM_SAMPLE_RATE_HZ;
    printf("dma_cap: %" PRIu32 " samples in %" PRIu32 " us, expected %" PRIu32
           " us, min %u max %u mean %.1f\n",
           count, duration, expected, (unsigned)min, (unsigned)max, (double)sum / count);
}

static void start_block(uint32_t count, block_task_callback_t callback)
{
    if (telemetry_task_get_state() == TELEMETRY_STATE_RUN ||
        !block_task_start(count, callback)) {
        puts("error: adc busy");
    }
}

static void cmd_dma_cap(const command_t *command)
{
    uint32_t count;
    if (command->truncated || command->argc != 1 ||
        !parse_u32(command->argv[0], &count)) {
        puts("error: usage dma_cap <N>");
        return;
    }
    if (count == 0 || count > PLATFORM_BLOCK_MAX) {
        puts("error: N must be 1..8192");
        return;
    }
    start_block(count, print_dma_cap);
}

void api_send_frame(const stream_header_t *header, const uint8_t *data, uint32_t bytes)
{
    platform_write(header, sizeof(*header));
    platform_write(data, bytes);
}

static void cmd_stream_start(const command_t *command)
{
    uint32_t bits = 16;
    if (command->truncated || command->argc > 1 ||
        (command->argc == 1 && !parse_u32(command->argv[0], &bits)) ||
        (bits != 8 && bits != 16)) {
        puts("error: usage stream_start [8|16]");
        return;
    }
    if (telemetry_task_get_state() == TELEMETRY_STATE_RUN ||
        !stream_task_start((uint8_t)bits)) {
        puts("error: adc busy");
        return;
    }
    platform_blink_start(250);
    led_task_set_state(LED_STATE_OFF);
    printf("stream: started, %u Hz, %" PRIu32 " bit\n", PLATFORM_SAMPLE_RATE_HZ, bits);
}

static void cmd_stream_stop(const command_t *command)
{
    (void)command;
    if (stream_task_get_state() == STREAM_STATE_RUN) {
        stream_task_stop();
        platform_blink_stop();
    }
    printf("stream: stopped, %" PRIu32 " frames, %" PRIu32 " samples, "
           "%" PRIu32 " overruns\n", stream_task_get_frames(), stream_task_get_samples(),
           stream_task_get_overruns());
}

static void cmd_generate_tone(const command_t *command)
{
    uint32_t hz;
    if (command->truncated || command->argc != 1 || !parse_u32(command->argv[0], &hz)) {
        puts("error: usage generate_tone <Hz>");
        return;
    }
    if (!platform_tone_set(hz)) {
        puts("error: Hz must be 0 or 20..20000");
        return;
    }
    if (hz == 0) {
        puts("tone: off");
    } else {
        printf("tone: %" PRIu32 " Hz\n", hz);
    }
}

static void cmd_wdt_enable(const command_t *command)
{
    uint32_t timeout_ms;
    if (command->truncated || command->argc != 1 ||
        !parse_u32(command->argv[0], &timeout_ms)) {
        puts("error: usage wdt_enable <timeout_ms>");
        return;
    }
    if (!platform_watchdog_enable(timeout_ms)) {
        puts("error: timeout_ms must be 1..8388");
        return;
    }
    printf("wdt: enabled, timeout %" PRIu32 " ms\n", timeout_ms);
}

static void cmd_hang(const command_t *command)
{
    (void)command;
    puts("hang: superloop stopped");
    fflush(stdout);
    // The watchdog must recover while the superloop has stopped feeding it.
    for (;;) {
    }
}

static void cmd_reset_reason(const command_t *command)
{
    (void)command;
    uint32_t restarts;
    const bool watchdog = platform_watchdog_caused_reset(&restarts);
    printf("reset: %s, restarts %" PRIu32 "\n", watchdog ? "watchdog" : "other", restarts);
}

static uint32_t mic_sum(const uint16_t *samples, uint32_t count)
{
    uint32_t sum = 0;
    for (uint32_t i = 0; i < count; ++i) {
        sum += samples[i];
    }
    return sum;
}

static void print_mic_bias(const uint16_t *samples, uint32_t count, uint32_t duration)
{
    (void)duration;
    const float mean = (float)mic_sum(samples, count) / count;
    printf("mic: bias %.3f V\n", (double)platform_adc_volts(mean));
}

static void print_mic_level(const uint16_t *samples, uint32_t count, uint32_t duration)
{
    (void)duration;
    const int32_t center = (int32_t)(mic_sum(samples, count) / count);
    uint64_t squares = 0;
    uint32_t peak = 0;
    for (uint32_t i = 0; i < count; ++i) {
        const int32_t delta = (int32_t)samples[i] - center;
        const uint32_t magnitude = (uint32_t)(delta < 0 ? -delta : delta);
        squares += (uint64_t)magnitude * magnitude;
        if (magnitude > peak) {
            peak = magnitude;
        }
    }
    const float rms = sqrtf((float)squares / count);
    const uint32_t window_ms = (uint64_t)count * 1000 / PLATFORM_SAMPLE_RATE_HZ;
    printf("mic: level %.1f mV rms, peak %.1f mV, %" PRIu32 " ms\n",
           (double)platform_adc_volts(rms) * 1000, (double)platform_adc_volts(peak) * 1000,
           window_ms);
}

static void cmd_mic_bias(const command_t *command)
{
    (void)command;
    start_block(PLATFORM_SAMPLE_RATE_HZ / 10, print_mic_bias);
}

static void cmd_mic_level(const command_t *command)
{
    uint32_t window_ms = 100;
    if (command->truncated || command->argc > 1 ||
        (command->argc == 1 && !parse_u32(command->argv[0], &window_ms))) {
        puts("error: usage mic_level [<ms>]");
        return;
    }
    const uint64_t count = (uint64_t)window_ms * PLATFORM_SAMPLE_RATE_HZ / 1000;
    if (count == 0 || count > PLATFORM_BLOCK_MAX) {
        puts("error: ms must be 1..185");
        return;
    }
    start_block((uint32_t)count, print_mic_level);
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
    {"timer_blink_start", "blink by timer: timer_blink_start <period_ms>", cmd_timer_blink_start},
    {"timer_blink_stop", "stop timer blink and report toggles", cmd_timer_blink_stop},
    {"cap_start", "capture samples: cap_start <N> <period_us>", cmd_cap_start},
    {"cap_dump", "report capture intervals and samples", cmd_cap_dump},
    {"dma_cap", "capture an ADC block with DMA: dma_cap <N>", cmd_dma_cap},
    {"stream_start", "start sending ADC frames: stream_start [8|16]", cmd_stream_start},
    {"stream_stop", "stop streaming and report counters", cmd_stream_stop},
    {"generate_tone", "generate a PWM test tone: generate_tone <Hz>", cmd_generate_tone},
    {"wdt_enable", "enable watchdog: wdt_enable <timeout_ms>", cmd_wdt_enable},
    {"hang", "stop serving commands until hardware watchdog resets", cmd_hang},
    {"reset_reason", "explain last reset and report restart count", cmd_reset_reason},
    {"mic_bias", "measure microphone DC bias", cmd_mic_bias},
    {"mic_level", "measure microphone rms and peak: mic_level [<ms>]", cmd_mic_level},
    {0},
};
