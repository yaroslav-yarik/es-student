#include "platform.h"

#include "hardware/adc.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/pwm.h"
#include "hardware/watchdog.h"
#include "pico/stdlib.h"

#define VOLTAGE_PIN 26
#define VOLTAGE_ADC_CHANNEL 0
#define TEMP_ADC_CHANNEL 4
#define ADC_CLOCK_HZ 48000000.0f
#define WATCHDOG_MAX_MS 8388
#define TONE_PIN 20
#define TONE_TICKS_HZ 1000000U

static const unsigned led_pin = 25;
static const unsigned button_pin = 15;
static const unsigned charge_pin = 22;
static const float volts_per_count = 3.3f / 4096.0f;
static uint tone_slice;
static bool watchdog_reset;
static uint32_t watchdog_restarts;

typedef enum { ADC_FREE, ADC_CAPTURE, ADC_BLOCK, ADC_STREAM } adc_user_t;
static volatile adc_user_t adc_user;

static repeating_timer_t blink_timer;
static bool blink_running;
static volatile bool blink_on;
static volatile uint32_t blink_toggles;

static repeating_timer_t capture_timer;
static uint16_t capture_samples[PLATFORM_CAPTURE_MAX];
static uint32_t capture_times[PLATFORM_CAPTURE_MAX];
static uint32_t capture_count;
static uint32_t capture_period_us;
static volatile uint32_t capture_index;
static volatile uint32_t capture_handler_us;

static int block_channel;
static uint16_t block_samples[PLATFORM_BLOCK_MAX];
static uint32_t block_start_us;
static volatile uint32_t block_end_us;
static volatile bool block_ready;

static int stream_channels[2];
static _Alignas(4) uint8_t stream_buffers[2][PLATFORM_STREAM_BYTES];
static volatile bool stream_ready[2];
static volatile uint32_t stream_overruns;
static uint32_t stream_next;
static uint32_t stream_samples;

static bool on_blink(repeating_timer_t *timer)
{
    (void)timer;
    blink_on = !blink_on;
    gpio_put(led_pin, blink_on);
    ++blink_toggles;
    return true;
}

static bool on_capture(repeating_timer_t *timer)
{
    (void)timer;
    const uint32_t started_us = time_us_32();
    const uint32_t index = capture_index;
    capture_times[index] = started_us;
    capture_samples[index] = adc_read();
    capture_handler_us += time_us_32() - started_us;
    capture_index = index + 1;
    if (capture_index < capture_count) {
        return true;
    }
    adc_user = ADC_FREE;
    return false;
}

static void adc_one_shot(void)
{
    adc_run(false);
    adc_fifo_drain();
    adc_fifo_setup(false, false, 0, false, false);
    adc_set_clkdiv(0);
}

static void adc_free_running(bool bits8)
{
    adc_select_input(VOLTAGE_ADC_CHANNEL);
    adc_fifo_setup(true, true, 1, false, bits8);
    adc_set_clkdiv(ADC_CLOCK_HZ / PLATFORM_SAMPLE_RATE_HZ - 1.0f);
}

static void on_block_done(void)
{
    dma_channel_acknowledge_irq1(block_channel);
    block_end_us = time_us_32();
    adc_one_shot();
    block_ready = true;
    adc_user = ADC_FREE;
}

static void on_stream_buffer(void)
{
    for (uint i = 0; i < 2; ++i) {
        const int channel = stream_channels[i];
        if (!dma_channel_get_irq0_status(channel)) {
            continue;
        }
        dma_channel_acknowledge_irq0(channel);
        dma_channel_set_write_addr(channel, stream_buffers[i], false);
        if (stream_ready[i ^ 1U]) {
            ++stream_overruns;
        }
        stream_ready[i] = true;
    }
}

void platform_init(void)
{
    watchdog_reset = watchdog_enable_caused_reboot();
    watchdog_hw->scratch[0] = watchdog_reset ? watchdog_hw->scratch[0] + 1 : 0;
    watchdog_restarts = watchdog_hw->scratch[0];

    stdio_init_all();
    gpio_init(led_pin);
    gpio_set_dir(led_pin, GPIO_OUT);
    gpio_init(button_pin);
    gpio_set_dir(button_pin, GPIO_IN);
    gpio_pull_up(button_pin);
    gpio_init(charge_pin);
    gpio_put(charge_pin, false);
    gpio_set_dir(charge_pin, GPIO_OUT);

    adc_init();
    adc_gpio_init(VOLTAGE_PIN);
    adc_set_temp_sensor_enabled(true);

    tone_slice = pwm_gpio_to_slice_num(TONE_PIN);
    gpio_set_function(TONE_PIN, GPIO_FUNC_PWM);
    pwm_config tone_config = pwm_get_default_config();
    pwm_config_set_clkdiv(&tone_config, (float)clock_get_hz(clk_sys) / TONE_TICKS_HZ);
    pwm_init(tone_slice, &tone_config, true);
    pwm_set_gpio_level(TONE_PIN, 0);

    block_channel = dma_claim_unused_channel(true);
    dma_channel_set_irq1_enabled(block_channel, true);
    irq_set_exclusive_handler(DMA_IRQ_1, on_block_done);
    irq_set_enabled(DMA_IRQ_1, true);

    stream_channels[0] = dma_claim_unused_channel(true);
    stream_channels[1] = dma_claim_unused_channel(true);
    irq_set_exclusive_handler(DMA_IRQ_0, on_stream_buffer);
    irq_set_enabled(DMA_IRQ_0, true);
}

void platform_led_set(bool on)
{
    if (!blink_running) {
        gpio_put(led_pin, on);
    }
}

bool platform_button_read(void)
{
    return !gpio_get(button_pin);
}

float platform_voltage_read(void)
{
    adc_select_input(VOLTAGE_ADC_CHANNEL);
    return adc_read() * volts_per_count;
}

float platform_temp_read(void)
{
    adc_select_input(TEMP_ADC_CHANNEL);
    const float voltage = adc_read() * volts_per_count;
    return 27.0f - (voltage - 0.706f) / 0.001721f;
}

void platform_charge_set(bool on)
{
    gpio_put(charge_pin, on);
}

bool platform_blink_start(uint32_t period_ms)
{
    if (period_ms < 10 || period_ms > 60000) {
        return false;
    }

    platform_blink_stop();
    blink_toggles = 0;
    blink_running = add_repeating_timer_ms(-(int32_t)period_ms, on_blink, NULL, &blink_timer);
    return blink_running;
}

uint32_t platform_blink_stop(void)
{
    if (blink_running) {
        cancel_repeating_timer(&blink_timer);
        blink_running = false;
    }
    blink_on = false;
    gpio_put(led_pin, false);
    return blink_toggles;
}

bool platform_adc_busy(void)
{
    return adc_user != ADC_FREE;
}

bool platform_capture_start(uint32_t count, uint32_t period_us)
{
    if (platform_adc_busy() || count == 0 || count > PLATFORM_CAPTURE_MAX || period_us < 10) {
        return false;
    }

    adc_select_input(VOLTAGE_ADC_CHANNEL);
    capture_count = count;
    capture_period_us = period_us;
    capture_index = 0;
    capture_handler_us = 0;
    adc_user = ADC_CAPTURE;
    if (!add_repeating_timer_us(-(int64_t)period_us, on_capture, NULL, &capture_timer)) {
        capture_count = 0;
        adc_user = ADC_FREE;
        return false;
    }
    return true;
}

bool platform_capture_done(void)
{
    return capture_count != 0 && capture_index == capture_count;
}

void platform_capture_get(platform_capture_t *capture)
{
    *capture = (platform_capture_t) {
        .samples = capture_samples,
        .count = capture_count,
        .period_us = capture_period_us,
    };
    if (capture_count < 2) {
        return;
    }

    uint32_t shortest = UINT32_MAX;
    uint32_t longest = 0;
    for (uint32_t i = 1; i < capture_count; ++i) {
        const uint32_t interval = capture_times[i] - capture_times[i - 1];
        if (interval < shortest) {
            shortest = interval;
        }
        if (interval > longest) {
            longest = interval;
        }
    }
    const uint32_t duration = capture_times[capture_count - 1] - capture_times[0];
    capture->min_interval_us = shortest;
    capture->max_interval_us = longest;
    capture->handler_percent = duration ? 100.0f * capture_handler_us / duration : 0;
}

static dma_channel_config adc_dma_config(int channel, bool bits8)
{
    dma_channel_config config = dma_channel_get_default_config(channel);
    channel_config_set_transfer_data_size(&config, bits8 ? DMA_SIZE_8 : DMA_SIZE_16);
    channel_config_set_read_increment(&config, false);
    channel_config_set_write_increment(&config, true);
    channel_config_set_dreq(&config, DREQ_ADC);
    return config;
}

bool platform_block_start(uint32_t count)
{
    if (platform_adc_busy() || count == 0 || count > PLATFORM_BLOCK_MAX) {
        return false;
    }

    adc_free_running(false);
    dma_channel_config config = adc_dma_config(block_channel, false);
    block_ready = false;
    adc_user = ADC_BLOCK;
    dma_channel_configure(block_channel, &config, block_samples, &adc_hw->fifo, count, true);
    block_start_us = time_us_32();
    adc_run(true);
    return true;
}

bool platform_block_done(void)
{
    return block_ready;
}

const uint16_t *platform_block_samples(void)
{
    return block_samples;
}

uint32_t platform_block_time_us(void)
{
    return block_end_us - block_start_us;
}

bool platform_stream_start(uint8_t bits)
{
    if (platform_adc_busy() || (bits != 8 && bits != 16)) {
        return false;
    }

    const bool bits8 = bits == 8;
    stream_samples = PLATFORM_STREAM_BYTES * 8 / bits;
    adc_free_running(bits8);
    for (uint i = 0; i < 2; ++i) {
        const int channel = stream_channels[i];
        dma_channel_config config = adc_dma_config(channel, bits8);
        channel_config_set_chain_to(&config, stream_channels[i ^ 1U]);
        stream_ready[i] = false;
        dma_channel_acknowledge_irq0(channel);
        dma_channel_configure(channel, &config, stream_buffers[i], &adc_hw->fifo,
                              stream_samples, false);
        dma_channel_set_irq0_enabled(channel, true);
    }
    stream_overruns = 0;
    stream_next = 0;
    adc_user = ADC_STREAM;
    dma_channel_start(stream_channels[0]);
    adc_run(true);
    return true;
}

void platform_stream_stop(void)
{
    if (adc_user != ADC_STREAM) {
        return;
    }

    adc_run(false);
    // RP2040-E13: an aborted transfer may finish and trigger the next channel.
    for (uint i = 0; i < 2; ++i) {
        const int channel = stream_channels[i];
        dma_channel_set_irq0_enabled(channel, false);
        dma_channel_config config = dma_get_channel_config(channel);
        channel_config_set_chain_to(&config, channel);
        dma_channel_set_config(channel, &config, false);
    }
    for (uint i = 0; i < 2; ++i) {
        const int channel = stream_channels[i];
        dma_channel_abort(channel);
        dma_channel_acknowledge_irq0(channel);
    }

    adc_one_shot();
    adc_user = ADC_FREE;
}

const uint8_t *platform_stream_next(uint32_t *samples)
{
    if (!stream_ready[stream_next]) {
        return NULL;
    }
    *samples = stream_samples;
    return stream_buffers[stream_next];
}

void platform_stream_release(void)
{
    stream_ready[stream_next] = false;
    stream_next ^= 1U;
}

uint32_t platform_stream_overruns(void)
{
    return stream_overruns;
}

void platform_write(const void *data, uint32_t bytes)
{
    stdio_put_string(data, (int)bytes, false, false);
}

bool platform_tone_set(uint32_t hz)
{
    if (hz == 0) {
        pwm_set_gpio_level(TONE_PIN, 0);
        return true;
    }
    if (hz < 20 || hz > 20000) {
        return false;
    }

    const uint32_t period = (TONE_TICKS_HZ + hz / 2) / hz;
    pwm_set_wrap(tone_slice, (uint16_t)(period - 1));
    pwm_set_gpio_level(TONE_PIN, (uint16_t)(period / 2));
    return true;
}

bool platform_watchdog_enable(uint32_t timeout_ms)
{
    if (timeout_ms == 0 || timeout_ms > WATCHDOG_MAX_MS) {
        return false;
    }

    watchdog_enable(timeout_ms, true);
    return true;
}

void platform_watchdog_feed(void)
{
    watchdog_update();
}

bool platform_watchdog_caused_reset(uint32_t *restarts)
{
    *restarts = watchdog_restarts;
    return watchdog_reset;
}

float platform_adc_volts(float code)
{
    return code * volts_per_count;
}
