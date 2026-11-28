#include "platform.h"

#include "hardware/adc.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/uart.h"
#include "pico/stdlib.h"

#define LINE_PIN 22
#define VOLTAGE_PIN 26
#define UART_BAUD 115200
#define UART0_TX_PIN 0
#define UART0_RX_PIN 1
#define UART1_TX_PIN 8
#define UART1_RX_PIN 9

static const unsigned led_pin = 25;
static const unsigned button_pin = 15;
static volatile uint8_t rx_buffer[128];
static volatile uint32_t rx_count;
static volatile uint32_t accumulated_errors[2];

static int block_dma_channel;
static uint16_t block_samples[PLATFORM_BLOCK_MAX];
static uint32_t block_start_us;
static volatile uint32_t block_duration_us;
static volatile bool block_running;
static volatile bool block_ready;

static void on_uart0_rx(void)
{
    while (uart_is_readable(uart0)) {
        const uint32_t entry = uart_get_hw(uart0)->dr;
        accumulated_errors[PLATFORM_UART0] |= (entry >> 8) & 0xf;
        if (rx_count < sizeof(rx_buffer)) {
            rx_buffer[rx_count++] = (uint8_t)entry;
        }
    }
}

static void adc_one_shot(void)
{
    adc_run(false);
    adc_fifo_drain();
    adc_fifo_setup(false, false, 0, false, false);
}

static void adc_free_running(void)
{
    adc_select_input(0);
    adc_fifo_setup(true, true, 1, false, false);
    adc_set_clkdiv(0);
}

static void on_block_done(void)
{
    dma_channel_acknowledge_irq1(block_dma_channel);
    block_duration_us = time_us_32() - block_start_us;
    adc_one_shot();
    block_running = false;
    block_ready = true;
}

void platform_init(void)
{
    stdio_init_all();
    gpio_init(led_pin);
    gpio_set_dir(led_pin, GPIO_OUT);
    gpio_init(button_pin);
    gpio_set_dir(button_pin, GPIO_IN);
    gpio_pull_up(button_pin);
    gpio_init(LINE_PIN);
    platform_line_set(PLATFORM_LINE_PUSH_PULL, false);
    adc_init();
    adc_gpio_init(VOLTAGE_PIN);
    uart_init(uart0, UART_BAUD);
    platform_uart_loop_set(false);
    uart_init(uart1, UART_BAUD);
    gpio_set_function(UART1_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(UART1_RX_PIN, GPIO_FUNC_UART);
    irq_set_exclusive_handler(UART0_IRQ, on_uart0_rx);
    irq_set_enabled(UART0_IRQ, true);

    block_dma_channel = dma_claim_unused_channel(true);
    dma_channel_set_irq1_enabled(block_dma_channel, true);
    irq_set_exclusive_handler(DMA_IRQ_1, on_block_done);
    irq_set_enabled(DMA_IRQ_1, true);
}

void platform_led_set(bool on)
{
    gpio_put(led_pin, on);
}

bool platform_button_read(void)
{
    return !gpio_get(button_pin);
}

void platform_line_set(platform_line_mode_t mode, bool high)
{
    if (mode == PLATFORM_LINE_PUSH_PULL) {
        gpio_disable_pulls(LINE_PIN);
        gpio_put(LINE_PIN, high);
        gpio_set_dir(LINE_PIN, GPIO_OUT);
    } else {
        gpio_put(LINE_PIN, false);
        gpio_pull_up(LINE_PIN);
        gpio_set_dir(LINE_PIN, high ? GPIO_IN : GPIO_OUT);
    }
}

float platform_voltage_read(void)
{
    adc_select_input(0);
    return adc_read() * (3.3f / 4096.0f);
}

static uart_inst_t *uart_of(platform_uart_t uart)
{
    return uart == PLATFORM_UART0 ? uart0 : uart1;
}

void platform_uart_loop_set(bool internal)
{
    gpio_function_t function = internal ? GPIO_FUNC_NULL : GPIO_FUNC_UART;
    gpio_set_function(UART0_TX_PIN, function);
    gpio_set_function(UART0_RX_PIN, function);
    if (internal) {
        hw_set_bits(&uart_get_hw(uart0)->cr, UART_UARTCR_LBE_BITS);
    } else {
        hw_clear_bits(&uart_get_hw(uart0)->cr, UART_UARTCR_LBE_BITS);
    }
}

void platform_uart_clear(platform_uart_t uart)
{
    uart_inst_t *instance = uart_of(uart);
    while (uart_is_readable(instance)) {
        (void)uart_get_hw(instance)->dr;
    }
    uart_get_hw(instance)->rsr = 0;
    accumulated_errors[uart] = 0;
    if (uart == PLATFORM_UART0) {
        rx_count = 0;
    }
}

bool platform_uart_put(platform_uart_t uart, uint8_t byte)
{
    uart_inst_t *instance = uart_of(uart);
    if (!uart_is_writable(instance)) {
        return false;
    }
    uart_putc_raw(instance, byte);
    return true;
}

bool platform_uart_busy(platform_uart_t uart)
{
    return (uart_get_hw(uart_of(uart))->fr & UART_UARTFR_BUSY_BITS) != 0;
}

size_t platform_uart_read(platform_uart_t uart, uint8_t *data, size_t capacity)
{
    uart_inst_t *instance = uart_of(uart);
    size_t size = 0;
    if (uart == PLATFORM_UART0) {
        // The exchange task waits for the line to go quiet before taking the result.
        const size_t buffered = rx_count;
        while (size < buffered && size < capacity) {
            data[size] = rx_buffer[size];
            ++size;
        }
    }
    while (size < capacity && uart_is_readable(instance)) {
        const uint32_t entry = uart_get_hw(instance)->dr;
        data[size++] = (uint8_t)entry;
        accumulated_errors[uart] |= (entry >> 8) & 0xf;
    }
    return size;
}

uint32_t platform_uart_errors(platform_uart_t uart)
{
    return (uart_get_hw(uart_of(uart))->rsr & 0xf) | accumulated_errors[uart];
}

uint32_t platform_uart_baud_set(platform_uart_t uart, uint32_t baud)
{
    return uart_set_baudrate(uart_of(uart), baud);
}

void platform_uart_parity_set(platform_uart_t uart, platform_parity_t parity)
{
    static const uart_parity_t parities[] = {UART_PARITY_NONE, UART_PARITY_EVEN, UART_PARITY_ODD};
    uart_set_format(uart_of(uart), 8, 1, parities[parity]);
}

void platform_uart_rx_irq_set(bool on)
{
    uart_set_irqs_enabled(uart0, on, false);
}

bool platform_block_start(uint32_t count)
{
    if (block_running || count == 0 || count > PLATFORM_BLOCK_MAX) {
        return false;
    }
    adc_free_running();
    dma_channel_config config = dma_channel_get_default_config(block_dma_channel);
    channel_config_set_dreq(&config, DREQ_ADC);
    channel_config_set_transfer_data_size(&config, DMA_SIZE_16);
    channel_config_set_read_increment(&config, false);
    channel_config_set_write_increment(&config, true);
    block_ready = false;
    block_running = true;
    dma_channel_configure(block_dma_channel, &config, block_samples, &adc_hw->fifo, count, true);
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
    return block_duration_us;
}
